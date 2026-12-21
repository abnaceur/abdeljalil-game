// Draw the native platform splash with the game's own HUD and type atlas.
#include "Renderer.h"
#include <GL/glcorearb.h>
#include <SDL2/SDL.h>
#include <filesystem>
#include <fstream>
#include <iostream>

using namespace td;
int main()try{
    const int w=960,h=540;
    std::ifstream src("Content/DriveData/Type.td",std::ios::binary);
    const Bytes type(std::istreambuf_iterator<char>(src),{});
    Hud hud;
    if(!hud.load(Reader(type)))throw std::runtime_error("Cannot read the type atlas");
    if(SDL_Init(SDL_INIT_VIDEO))throw std::runtime_error(SDL_GetError());
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,5);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
    auto* window=SDL_CreateWindow("Tideline splash",0,0,w,h,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    auto context=window?SDL_GL_CreateContext(window):nullptr;
    if(!context)throw std::runtime_error(SDL_GetError());
    {
        Renderer renderer;
        renderer.load("Linux");
        renderer.drawOverlay(hud.loading(w,h,.16f,{}),w,h);
        auto* surface=SDL_CreateRGBSurfaceWithFormat(0,w,h,24,SDL_PIXELFORMAT_RGB24);
        if(!surface)throw std::runtime_error(SDL_GetError());
        Bytes bottomUp(w*h*3);
        glPixelStorei(GL_PACK_ALIGNMENT,1);
        glReadPixels(0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE,bottomUp.data());
        for(int y=0;y<h;++y)
            std::copy_n(bottomUp.data()+w*3*(h-y-1),w*3,static_cast<unsigned char*>(surface->pixels)+surface->pitch*y);
        std::filesystem::create_directories("Content/Splash");
        if(SDL_SaveBMP(surface,"Content/Splash/Splash.bmp"))throw std::runtime_error(SDL_GetError());
        SDL_FreeSurface(surface);
        renderer.photograph(".work/splash.png",w,h);
    }
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}catch(const std::exception& ex){std::cerr<<ex.what()<<std::endl;return 1;}
