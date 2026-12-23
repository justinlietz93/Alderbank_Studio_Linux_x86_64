#pragma once
#include <cstdint>

// SDL 2 public C ABI. Only the window, renderer and input functions used here
// are declared, so building on Linux requires the runtime libraries and a C++ compiler.
using Uint8=std::uint8_t;
using Uint16=std::uint16_t;
using Uint32=std::uint32_t;
using Sint32=std::int32_t;
struct SDL_Window; struct SDL_Renderer; struct SDL_Texture;
struct SDL_Rect { int x,y,w,h; };
struct SDL_Keysym { int scancode; Sint32 sym; Uint16 mod; Uint32 unused; };
struct SDL_KeyboardEvent { Uint32 type,timestamp,windowID; Uint8 state,repeat,padding2,padding3; SDL_Keysym keysym; };
struct SDL_MouseButtonEvent { Uint32 type,timestamp,windowID,which; Uint8 button,state,clicks,padding1; Sint32 x,y; };
struct SDL_MouseMotionEvent { Uint32 type,timestamp,windowID,which,state; Sint32 x,y,xrel,yrel; };
struct SDL_MouseWheelEvent { Uint32 type,timestamp,windowID,which; Sint32 x,y; Uint32 direction; float preciseX,preciseY; Sint32 mouseX,mouseY; };
struct SDL_WindowEvent { Uint32 type,timestamp,windowID; Uint8 event,padding1,padding2,padding3; Sint32 data1,data2; };
union SDL_Event { Uint32 type; SDL_WindowEvent window; SDL_KeyboardEvent key; SDL_MouseButtonEvent button; SDL_MouseMotionEvent motion; SDL_MouseWheelEvent wheel; std::uint64_t align; Uint8 padding[56]; };
static_assert(sizeof(SDL_Event)==56 && sizeof(SDL_KeyboardEvent)==32);
constexpr Uint32 SDL_INIT_VIDEO=0x20, SDL_WINDOW_SHOWN=4, SDL_WINDOW_RESIZABLE=0x20, SDL_RENDERER_SOFTWARE=1;
constexpr Uint32 SDL_PIXELFORMAT_ARGB8888=0x16362004, SDL_TEXTUREACCESS_STREAMING=1;
constexpr int SDL_WINDOWPOS_CENTERED=0x2fff0000;
constexpr Uint32 SDL_QUIT=0x100,SDL_WINDOWEVENT=0x200,SDL_KEYDOWN=0x300,SDL_KEYUP=0x301,SDL_MOUSEMOTION=0x400,SDL_MOUSEBUTTONDOWN=0x401,SDL_MOUSEBUTTONUP=0x402,SDL_MOUSEWHEEL=0x403;
constexpr Uint8 SDL_WINDOWEVENT_EXPOSED=3,SDL_WINDOWEVENT_SIZE_CHANGED=6,SDL_WINDOWEVENT_LEAVE=11,SDL_WINDOWEVENT_FOCUS_GAINED=12,SDL_WINDOWEVENT_FOCUS_LOST=13,SDL_WINDOWEVENT_CLOSE=14;
constexpr Uint8 SDL_BUTTON_LEFT=1,SDL_BUTTON_MIDDLE=2,SDL_BUTTON_RIGHT=3,SDL_PRESSED=1,SDL_RELEASED=0;
constexpr Uint32 SDL_BUTTON_LMASK=1,SDL_BUTTON_MMASK=2,SDL_BUTTON_RMASK=4;
constexpr Sint32 SDLK_LEFT=1073741904,SDLK_RIGHT=1073741903,SDLK_UP=1073741906,SDLK_DOWN=1073741905,SDLK_ESCAPE=27,SDLK_RETURN=13,SDLK_SPACE=32,SDLK_TAB=9;
extern "C" {
int SDL_SetHint(const char*,const char*); int SDL_Init(Uint32); void SDL_Quit();
const char* SDL_GetError(); const char* SDL_GetCurrentVideoDriver();
SDL_Window* SDL_CreateWindow(const char*,int,int,int,int,Uint32);
void SDL_DestroyWindow(SDL_Window*); void SDL_SetWindowMinimumSize(SDL_Window*,int,int);
void SDL_SetWindowSize(SDL_Window*,int,int);
void SDL_GetWindowSize(SDL_Window*,int*,int*);
SDL_Renderer* SDL_CreateRenderer(SDL_Window*,int,Uint32);
void SDL_DestroyRenderer(SDL_Renderer*);
SDL_Texture* SDL_CreateTexture(SDL_Renderer*,Uint32,int,int,int);
void SDL_DestroyTexture(SDL_Texture*); int SDL_UpdateTexture(SDL_Texture*,const SDL_Rect*,const void*,int);
int SDL_RenderClear(SDL_Renderer*); int SDL_RenderCopy(SDL_Renderer*,SDL_Texture*,const SDL_Rect*,const SDL_Rect*);
void SDL_RenderPresent(SDL_Renderer*); int SDL_RenderReadPixels(SDL_Renderer*,const SDL_Rect*,Uint32,void*,int);
int SDL_PollEvent(SDL_Event*); int SDL_PushEvent(SDL_Event*); int SDL_WaitEventTimeout(SDL_Event*,int);
Uint32 SDL_GetMouseState(int*,int*); int SDL_CaptureMouse(int);
}
