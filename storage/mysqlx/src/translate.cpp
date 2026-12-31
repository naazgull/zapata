/*
  This is free and unencumbered software released into the public domain.

  Anyone is free to copy, modify, publish, use, compile, sell, or distribute
  this software, either in source code form or as a compiled binary, for any
  purpose, commercial or non-commercial, and by any means.

  In jurisdictions that recognize copyright laws, the author or authors of this
  software dedicate any and all copyright interest in the software to the public
  domain. We make this dedication for the benefit of the public at large and to
  the detriment of our heirs and successors. We intend this dedication to be an
  overt act of relinquishment in perpetuity of all present and future rights to
  this software under copyright law.

  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL THE
  AUTHORS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN
  ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
  WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
*/

// #include <mysqlx/xdevapi.h>
#include <cassert>
#include <zapata/mysqlx/translate.h>

namespace {
auto to_epoch(MYSQL_TIME const& _time) -> std::chrono::sys_time<std::chrono::milliseconds>;
}

zpt::storage::mysqlx::result_set_metadata::result_set_metadata(MYSQL_STMT* _statement) {
    if (_statement != nullptr) {
        this->__metadata = mysql_stmt_result_metadata(_statement);
        if (this->__metadata != nullptr) {
            this->__column_count = mysql_num_fields(this->__metadata);
            this->__bind = zpt::allocate_array<MYSQL_BIND>(this->__column_count);

            for (size_t _idx = 0; _idx != this->__column_count; ++_idx) {
                auto _col = mysql_fetch_field_direct(this->__metadata, _idx);

                std::memset(&this->__bind[_idx], 0, sizeof(MYSQL_BIND));

                size_t _buffer_length = 0;
                switch (_col->type) {
                    case MYSQL_TYPE_DECIMAL:
                    case MYSQL_TYPE_NEWDECIMAL: {
                        _buffer_length = 68;
                        break;
                    }
                    case MYSQL_TYPE_TINY:
                    case MYSQL_TYPE_BOOL: {
                        _buffer_length = sizeof(std::int8_t);
                        break;
                    }
                    case MYSQL_TYPE_SHORT:
                    case MYSQL_TYPE_YEAR: {
                        _buffer_length = sizeof(std::int16_t);
                        break;
                    }
                    case MYSQL_TYPE_LONG:
                    case MYSQL_TYPE_INT24: {
                        _buffer_length = sizeof(std::int32_t);
                        break;
                    }
                    case MYSQL_TYPE_LONGLONG:
                    case MYSQL_TYPE_BIT: {
                        _buffer_length = sizeof(std::int64_t);
                        break;
                    }
                    case MYSQL_TYPE_FLOAT: {
                        _buffer_length = sizeof(float);
                        break;
                    }
                    case MYSQL_TYPE_DOUBLE: {
                        _buffer_length = sizeof(double);
                        break;
                    }
                    case MYSQL_TYPE_TIMESTAMP:
                    case MYSQL_TYPE_TIMESTAMP2:
                    case MYSQL_TYPE_DATE:
                    case MYSQL_TYPE_NEWDATE:
                    case MYSQL_TYPE_TIME:
                    case MYSQL_TYPE_TIME2:
                    case MYSQL_TYPE_DATETIME:
                    case MYSQL_TYPE_DATETIME2: {
                        _buffer_length = sizeof(MYSQL_TIME);
                        break;
                    }
                    case MYSQL_TYPE_VARCHAR:
                    case MYSQL_TYPE_VAR_STRING:
                    case MYSQL_TYPE_JSON:
                    case MYSQL_TYPE_ENUM:
                    case MYSQL_TYPE_TINY_BLOB:
                    case MYSQL_TYPE_MEDIUM_BLOB:
                    case MYSQL_TYPE_LONG_BLOB:
                    case MYSQL_TYPE_BLOB:
                    case MYSQL_TYPE_STRING: {
                        const size_t _buffer_max = 64;
                        _buffer_length = std::min<size_t>(_buffer_max, _col->length);
                        break;
                    }
                    case MYSQL_TYPE_GEOMETRY:
                    case MYSQL_TYPE_INVALID:
                    case MYSQL_TYPE_NULL:
                    case MYSQL_TYPE_TYPED_ARRAY:
                    case MYSQL_TYPE_SET: {
                        assert(false);
                        return;
                    }
                    default: {
                        assert(false);
                        return;
                    }
                }

                this->__bind[_idx].buffer = std::malloc(_buffer_length);
                this->__bind[_idx].buffer_length = _buffer_length;
                this->__bind[_idx].buffer_type = _col->type;

                this->__bind[_idx].length =
                  static_cast<unsigned long*>(std::malloc(sizeof(unsigned long)));
                this->__bind[_idx].is_null = static_cast<bool*>(std::malloc(sizeof(bool)));
                this->__bind[_idx].error = static_cast<bool*>(std::malloc(sizeof(bool)));
                this->__bind[_idx].is_unsigned = ((_col->flags & UNSIGNED_FLAG) == UNSIGNED_FLAG);

                *this->__bind[_idx].length = 0;
                *this->__bind[_idx].is_null = false;
                *this->__bind[_idx].error = 0;
            }
        }
    }
}

zpt::storage::mysqlx::result_set_metadata::result_set_metadata(result_set_metadata&& rhs)
  : __bind{ std::move(rhs.__bind) }
  , __column_count{ rhs.__column_count }
  , __metadata{ std::move(rhs.__metadata) } {}

zpt::storage::mysqlx::result_set_metadata::~result_set_metadata() {
    if (this->__column_count != 0) {
        for (size_t _idx = 0; _idx != this->__column_count; ++_idx) {
            std::free(this->__bind[_idx].buffer);
            std::free(this->__bind[_idx].length);
            std::free(this->__bind[_idx].is_null);
            std::free(this->__bind[_idx].error);
        }
        mysql_free_result(this->__metadata);
    }
}

auto zpt::storage::mysqlx::result_set_metadata::operator=(result_set_metadata&& rhs)
  -> result_set_metadata& {
    this->__bind = std::move(rhs.__bind);
    this->__column_count = rhs.__column_count;
    this->__metadata = std::move(rhs.__metadata);
    return (*this);
}

auto zpt::storage::mysqlx::result_set_metadata::name(size_t _column) const -> std::string {
    auto _info = mysql_fetch_field_direct(this->__metadata, _column);
    return std::string{ _info->name, _info->name_length };
}

auto zpt::storage::mysqlx::result_set_metadata::type(size_t _column) const -> enum_field_types {
    return mysql_fetch_field_direct(this->__metadata, _column)->type;
}

auto zpt::storage::mysqlx::result_set_metadata::flags(size_t _column) const -> unsigned int {
    return mysql_fetch_field_direct(this->__metadata, _column)->flags;
}

auto zpt::storage::mysqlx::result_set_metadata::charset(size_t _column) const -> unsigned int {
    return mysql_fetch_field_direct(this->__metadata, _column)->charsetnr;
}

auto zpt::storage::mysqlx::to_json(MYSQL_STMT* _statement,
                                   zpt::storage::mysqlx::result_set_metadata& _cols) -> zpt::json {
    auto _record = zpt::json::object();

    for (size_t _col_idx = 0; _col_idx != _cols.__column_count; ++_col_idx) {
        auto _name = _cols.name(_col_idx);
        if (*_cols.__bind[_col_idx].is_null) {
            _record[_name] = json_null;
            continue;
        }

        switch (_cols.type(_col_idx)) {
            case MYSQL_TYPE_NULL: {
                _record[_name] = json_null;
                break;
            }
            case MYSQL_TYPE_BIT: {
                _record[_name] = _cols.get<std::uint64_t>(_statement, _col_idx);
                break;
            }
            case MYSQL_TYPE_BOOL: {
                _record[_name] = _cols.get<bool>(_statement, _col_idx);
                break;
            }
            case MYSQL_TYPE_TINY:
                if (_cols.__bind[_col_idx].is_unsigned) {
                    _record[_name] = _cols.get<std::uint8_t>(_statement, _col_idx);
                }
                else { _record[_name] = _cols.get<std::int8_t>(_statement, _col_idx); }
                break;
            case MYSQL_TYPE_SHORT:
                if (_cols.__bind[_col_idx].is_unsigned) {
                    _record[_name] = _cols.get<std::uint16_t>(_statement, _col_idx);
                }
                else { _record[_name] = _cols.get<std::int16_t>(_statement, _col_idx); }
                break;
            case MYSQL_TYPE_INT24:
            case MYSQL_TYPE_LONG: {
                if (_cols.__bind[_col_idx].is_unsigned) {
                    _record[_name] = _cols.get<std::uint32_t>(_statement, _col_idx);
                }
                else { _record[_name] = _cols.get<std::int32_t>(_statement, _col_idx); }
                break;
            }
            case MYSQL_TYPE_LONGLONG: {
                if (_cols.__bind[_col_idx].is_unsigned) {
                    _record[_name] = _cols.get<std::uint64_t>(_statement, _col_idx);
                }
                else { _record[_name] = _cols.get<long long>(_statement, _col_idx); }
                break;
            }
            case MYSQL_TYPE_FLOAT: {
                _record[_name] = _cols.get<float>(_statement, _col_idx);
                break;
            }
            case MYSQL_TYPE_DECIMAL:
            case MYSQL_TYPE_NEWDECIMAL: {
                _record[_name] = _cols.get<std::string>(_statement, _col_idx);
                break;
            }
            case MYSQL_TYPE_DOUBLE: {
                _record[_name] = _cols.get<double>(_statement, _col_idx);
                break;
            }
            case MYSQL_TYPE_ENUM:
            case MYSQL_TYPE_VARCHAR:
            case MYSQL_TYPE_VAR_STRING:
            case MYSQL_TYPE_STRING: {
                _record[_name] = _cols.get<std::string>(_statement, _col_idx);
                break;
            }
            case MYSQL_TYPE_TINY_BLOB:
            case MYSQL_TYPE_MEDIUM_BLOB:
            case MYSQL_TYPE_LONG_BLOB:
            case MYSQL_TYPE_BLOB: {
                if (_cols.charset(_col_idx) == 63) { // JSON
                    _record[_name] =
                      zpt::json::parse_json_str(_cols.get<std::string>(_statement, _col_idx));
                }
                else { _record[_name] = _cols.get<std::string>(_statement, _col_idx); }
                break;
            }
            case MYSQL_TYPE_JSON: {
                _record[_name] =
                  zpt::json::parse_json_str(_cols.get<std::string>(_statement, _col_idx));
                break;
            }
            case MYSQL_TYPE_TYPED_ARRAY:
            case MYSQL_TYPE_GEOMETRY:
            case MYSQL_TYPE_SET: {
                _record[_name] = nullptr;
                break;
            }
            case MYSQL_TYPE_TIME2:
            case MYSQL_TYPE_TIME: {
                auto _time = _cols.get<MYSQL_TIME>(_statement, _col_idx);
                std::ostringstream _oss;
                _oss << (_time.neg ? "-" : "") << std::setfill('0') << std::setw(2) << _time.hour
                     << ":" << std::setfill('0') << std::setw(2) << _time.minute << ":"
                     << std::setfill('0') << std::setw(2) << _time.second << "."
                     << std::setfill('0') << std::setw(3) << _time.second_part;
                _record[_name] = _oss.str();
                break;
            }
            case MYSQL_TYPE_YEAR: {
                _record[_name] = _cols.get<short>(_statement, _col_idx);
                break;
            }
            case MYSQL_TYPE_NEWDATE:
            case MYSQL_TYPE_DATE: {
                auto _date = _cols.get<MYSQL_TIME>(_statement, _col_idx);
                _record[_name] = zpt::json::date(::to_epoch(_date).time_since_epoch().count());
                break;
            }
            case MYSQL_TYPE_TIMESTAMP2:
            case MYSQL_TYPE_TIMESTAMP: {
                auto _timestamp = _cols.get<MYSQL_TIME>(_statement, _col_idx);
                _record[_name] = zpt::json::date(::to_epoch(_timestamp).time_since_epoch().count());
                break;
            }
            case MYSQL_TYPE_DATETIME2:
            case MYSQL_TYPE_DATETIME: {
                auto _datetime = _cols.get<MYSQL_TIME>(_statement, _col_idx);
                _record[_name] = zpt::json::date(::to_epoch(_datetime).time_since_epoch().count());
                break;
            }
            case MYSQL_TYPE_INVALID: {
                break;
            }
            default: {
                assert(false);
                break;
            }
        }
    }

    return _record;
}

auto zpt::storage::mysqlx::to_query(zpt::json _fields, zpt::json _filter) -> std::string {
    std::ostringstream _oss;

    _oss << "select ";
    if (_fields->size() != 0) {
        bool _first{ true };
        for (auto const& [_, __, _field] : _fields) {
            if (!_first) { _oss << ", "; }
            _first = false;
            _oss << zpt::storage::mysqlx::quote_name(_field);
        }
    }
    else { _oss << "*"; }
    _oss << " from {}";

    if (_filter->ok() && _filter->string().length() != 0) {
        _oss << " where " << _filter->string();
    }

    return _oss.str();
}

auto zpt::storage::mysqlx::to_insert(zpt::json _to_insert) -> std::string {
    std::ostringstream _oss;

    _oss << "insert into {} (";
    bool _first{ true };
    for (auto&& [_, __, _record] : _to_insert) {
        if (!_record->is_object() || _record->size() == 0) { continue; }
        for (auto&& [_, _key, _value] : _record) {
            if (!_first) { _oss << ", "; }
            _first = false;
            _oss << zpt::storage::mysqlx::quote_name(_key);
        }
        break;
    }
    _oss << ") values ";
    _first = true;
    for (auto&& [_, __, _record] : _to_insert) {
        if (!_record->is_object() || _record->size() == 0) { continue; }
        if (!_first) { _oss << ", "; }
        _first = false;
        _oss << "(";
        bool _first_value{ true };
        for (auto&& [_, _key, _value] : _record) {
            if (!_first_value) { _oss << ", "; }
            _first_value = false;
            _oss << zpt::storage::mysqlx::quote_value(_value);
        }
        _oss << ")";
    }
    _oss << ";" << std::flush;

    return _oss.str();
}

auto zpt::storage::mysqlx::to_update(zpt::json _to_update, zpt::json _pattern) -> std::string {
    std::ostringstream _oss;

    _oss << "update {} set ";
    zpt::storage::mysqlx::to_assignment_list(_to_update, _oss, ", ");
    if (_pattern->ok() && _pattern->string().length()) { _oss << " where " << _pattern->string(); }
    _oss << ";" << std::flush;

    return _oss.str();
}

auto zpt::storage::mysqlx::to_replace(zpt::json _to_replace) -> std::string {
    std::ostringstream _oss;

    _oss << "replace into {} set ";
    zpt::storage::mysqlx::to_assignment_list(_to_replace, _oss, ", ");
    _oss << ";" << std::flush;

    return _oss.str();
}

auto zpt::storage::mysqlx::to_delete(zpt::json _pattern) -> std::string {
    std::ostringstream _oss;

    _oss << "delete from {}";
    if (_pattern->ok() && _pattern->string().length()) { _oss << " where " << _pattern->string(); }
    _oss << ";" << std::flush;

    return _oss.str();
}

auto zpt::storage::mysqlx::to_assignment_list(zpt::json _to_convert,
                                              std::ostream& _out,
                                              std::string_view _separator) -> void {
    bool _first{ true };
    for (auto const& [_, _key, _value] : _to_convert) {
        if (!_first) { _out << _separator; }
        _first = false;
        _out << zpt::storage::mysqlx::quote_name(_key) << " = "
             << zpt::storage::mysqlx::quote_value(_value);
    }
}

auto zpt::storage::mysqlx::quote_value(zpt::json const& _to_quote) -> std::string {
    if (_to_quote == "null") { return static_cast<std::string>(_to_quote); }

    bool _needs = _to_quote->type() == zpt::JSString || _to_quote->type() == zpt::JSDate ||
                  _to_quote->type() == zpt::JSRegex || _to_quote->type() == zpt::JSArray ||
                  _to_quote->type() == zpt::JSObject;
    std::ostringstream _oss;
    _oss << (_needs ? "'" : "")
         << (_to_quote->ok() ? zpt::r_replace_multiple(static_cast<std::string>(_to_quote),
                                                       { "'", "{", "}" },
                                                       { "\\'", "{{", "}}" })
                             : "NULL")
         << (_needs ? "'" : "") << std::flush;
    return _oss.str();
}

auto zpt::storage::mysqlx::quote_name(std::string const& _to_quote) -> std::string {
    auto _dot = _to_quote.find(".");
    if (_dot != std::string::npos) {
        auto _column = _to_quote.substr(0, _dot);
        auto _member = _to_quote.substr(_dot + 1);
        return std::format(
          "`{}`->>\"$.{}\"", zpt::r_replace_multiple(_column, { "`" }, { "``" }), _member);
    }
    return std::format("`{}`", zpt::r_replace_multiple(_to_quote, { "`" }, { "``" }));
}

namespace {
auto to_epoch(MYSQL_TIME const& _time) -> std::chrono::sys_time<std::chrono::milliseconds> {
    expect(_time.month != 0 && _time.day != 0, "Zero date in MYSQL_TIME");

    auto _ymd = std::chrono::year{ static_cast<int>(_time.year) } /
                std::chrono::month{ static_cast<unsigned>(_time.month) } / _time.day;
    expect(_ymd.ok(), "Invalid date in MYSQL_TIME");

    return static_cast<std::chrono::sys_days>(_ymd) +
           std::chrono::hours{ static_cast<long long>(_time.hour) } +
           std::chrono::minutes{ static_cast<long long>(_time.minute) } +
           std::chrono::seconds{ static_cast<long long>(_time.second) } +
           std::chrono::milliseconds{ static_cast<long long>(_time.second_part) / 1000 };
}
} // namespace
