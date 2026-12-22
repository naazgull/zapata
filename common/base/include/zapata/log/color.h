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

/**
 * @file color.h
 * @brief Stream manipulators for colored fragments of log messages.
 *
 * Provides neutral stream manipulators that mark a fragment of a log message so
 * that the log emitter can render it in the requested ANSI color. The
 * manipulators carry no escape sequences themselves: streaming one inserts a
 * private sentinel into the message (the bytes 0x1F 'z' 'p' 't' followed by an
 * identifier byte), which the emitter translates into an SGR code when color is
 * enabled and strips when color is disabled or the JSON format is in use.
 * Messages that never stream a manipulator are passed through untouched.
 *
 * Color blocks nest: each color manipulator opens a block on top of the one
 * currently in effect, and @c zpt::color::reset closes the innermost open
 * block, restoring the color that was in effect before it (the log level color
 * when no marker block is open). The emitter restores parents by re-emitting
 * their SGR code, since the terminal has no nesting of its own.
 *
 * @par Example Usage
 * @code
 * zlog("user " << zpt::color::red << name << zpt::color::reset << " logged in", zpt::info);
 * @endcode
 */

#pragma once

#include <iostream>
#include <string>

namespace zpt {
namespace color {

/**
 * @brief Color marker streamed into a log message.
 *
 * Streaming a manipulator appends a private sentinel that the log emitter
 * recognizes; the identifier byte selects the color on the emitter side.
 */
struct manipulator {
    unsigned char id; ///< Color identifier understood by the log emitter.
};

/**
 * @brief Appends a color marker to the given stream.
 * @param _os The stream to append to.
 * @param _m The manipulator to stream.
 * @return The stream.
 */
inline auto operator<<(std::ostream& _os, manipulator const& _m) -> std::ostream& {
    static std::string const sentinel{ '\x1f', 'z', 'p', 't' };
    return _os << sentinel << static_cast<char>(_m.id);
}

/** @brief Standard black foreground (SGR 0;30). */
inline manipulator const black{ 1 };
/** @brief Standard red foreground (SGR 0;31). */
inline manipulator const red{ 2 };
/** @brief Standard green foreground (SGR 0;32). */
inline manipulator const green{ 3 };
/** @brief Standard yellow foreground (SGR 0;33). */
inline manipulator const yellow{ 4 };
/** @brief Standard blue foreground (SGR 0;34). */
inline manipulator const blue{ 5 };
/** @brief Standard magenta foreground (SGR 0;35). */
inline manipulator const magenta{ 6 };
/** @brief Standard cyan foreground (SGR 0;36). */
inline manipulator const cyan{ 7 };
/** @brief Standard white foreground (SGR 0;37). */
inline manipulator const white{ 8 };
/** @brief Bright black foreground (SGR 0;90). */
inline manipulator const brblack{ 9 };
/** @brief Bright red foreground (SGR 0;91). */
inline manipulator const brred{ 10 };
/** @brief Bright green foreground (SGR 0;92). */
inline manipulator const brgreen{ 11 };
/** @brief Bright yellow foreground (SGR 0;93). */
inline manipulator const bryellow{ 12 };
/** @brief Bright blue foreground (SGR 0;94). */
inline manipulator const brblue{ 13 };
/** @brief Bright magenta foreground (SGR 0;95). */
inline manipulator const brmagenta{ 14 };
/** @brief Bright cyan foreground (SGR 0;96). */
inline manipulator const brcyan{ 15 };
/** @brief Bright white foreground (SGR 0;97). */
inline manipulator const brwhite{ 16 };
/** @brief Closes the innermost open color block, restoring the parent color. */
inline manipulator const reset{ 0 };

} // namespace color
} // namespace zpt
