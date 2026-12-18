#include "app/Application.hpp"

#include <exception>
#include <iostream>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

int main()
{
#if defined(_WIN32)
   
    SetProcessDPIAware();
#endif

    try
    {
        marketlab::Application application;
        return application.run();
    }
    catch (const std::exception& error)
    {
        std::cerr << "Fatal error: " << error.what() << '\n';
        return 1;
    }
}
