#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <cstdio>

int main(int, char**)
{
    const int version = SDL_GetVersion();
    std::printf("EngineCross | SDL %d.%d.%d\n",
        SDL_VERSIONNUM_MAJOR(version),
        SDL_VERSIONNUM_MINOR(version),
        SDL_VERSIONNUM_MICRO(version));
    return 0;
}
