#include <zapata/net/socket.h>

auto main(int argc, char* argv[]) -> int {
    std::string _type{ argc > 1 ? argv[1] : "" };
    auto _enough_args = (_type == "-s") ? argc > 4 : argc > 2;
    if (_enough_args) {
        zpt::allocator<zpt::serversocketstream>::unique_pointer _ssock{ nullptr };
        if (_type == "-t") {
            std::istringstream _iss;
            _iss.str(std::string{ argv[2] });
            std::uint16_t _port{ 0 };
            _iss >> _port;
            _ssock = zpt::allocate_unique<zpt::serversocketstream>("tcp", "0.0.0.0", _port);
        }
        else if (_type == "-u") {
            std::string _path{ argv[2] };
            _ssock = zpt::allocate_unique<zpt::serversocketstream>("unix", _path);
        }
        else if (_type == "-s") {
            std::istringstream _iss;
            _iss.str(std::string{ argv[2] });
            std::uint16_t _port{ 0 };
            _iss >> _port;
            _ssock = zpt::allocate_unique<zpt::serversocketstream>(
              "tcp+ssl", "0.0.0.0", _port, std::string{ argv[3] }, std::string{ argv[4] });
        }

        do {
            auto _csock = (*_ssock)->accept();
            std::cout << ">>> connection accepted" << std::endl << std::flush;
            do {
                char _content{ '\0' };
                (*_csock) >> std::noskipws >> _content;
                std::cout << _content << std::flush;
            } while ((**_csock).good());
        } while (true);
    }
    return 0;
}
