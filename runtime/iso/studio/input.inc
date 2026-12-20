static int held(int n){return pad && SDL_JoystickNumButtons(pad)>n && SDL_JoystickGetButton(pad,n);}
static int controls(void){
    SDL_Event event;
    if(pad)SDL_JoystickUpdate();
    if(SDL_WasInit(SDL_INIT_VIDEO))while(SDL_PollEvent(&event))if(event.type==SDL_QUIT)return -1;
    Uint8 *k=SDL_GetKeyState(NULL);
    int x=pad?SDL_JoystickGetAxis(pad,0):0,z=pad?SDL_JoystickGetAxis(pad,1):0;
    if(k[SDLK_q] || (held(4)&&held(5)&&held(6)))return -1;
    return (k[SDLK_LEFT]||x< -9000?LEFT:0)|(k[SDLK_RIGHT]||x>9000?RIGHT:0)|
        (k[SDLK_UP]||z< -9000?UP:0)|(k[SDLK_DOWN]||z>9000?DOWN:0)|
        (k[SDLK_z]||k[SDLK_RETURN]||k[SDLK_SPACE]||held(0)?FIRE:0)|
        (k[SDLK_x]||held(2)?ROLL:0)|(k[SDLK_c]||held(1)?BURST:0)|
        (k[SDLK_v]||held(3)?HEAL:0)|(k[SDLK_ESCAPE]||held(8)||held(7)||held(6)||held(9)?MENU:0)|
        (k[SDLK_i]||held(4)?BAG:0)|(k[SDLK_m]||k[SDLK_TAB]||held(10)?CHART:0)|
        (k[SDLK_r]||held(5)?SWAP:0);
}
