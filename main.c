#include <SDL.h>
#include <stdio.h>
int main(int argc, char **argv) {
    SDL_Surface *screen;
    SDL_Event ev;
    Uint32 start;
    int i;
#ifdef PC_PREVIEW
    int preview = argc == 1;
    if (!preview && (argc != 2 || SDL_strcmp(argv[1], "--test") != 0)) {
        fprintf(stderr, "Usage: Screen [--test]\n");
        return 2;
    }
#else
    const int preview = 0;
#endif
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK) < 0) goto error;
    screen = SDL_SetVideoMode(320,240,16,SDL_SWSURFACE);
    if (!screen) goto error;
    if (SDL_NumJoysticks() > 0) SDL_JoystickOpen(0);
#ifdef PC_PREVIEW
    SDL_WM_SetCaption(preview ? "Caanoo Preview | 320x240 | Esc to close" :
                                "Caanoo Screen Test | 8 seconds", NULL);
#endif
    if (!preview) SDL_ShowCursor(SDL_DISABLE);
    for (i=0; i<8; ++i) {
        SDL_Rect r = {40*i,0,40,240};
        SDL_FillRect(screen,&r,SDL_MapRGB(screen->format,
            (i&4)?255:0,(i&2)?255:0,(i&1)?255:0));
    }
    if (SDL_Flip(screen)<0) goto error;
    start=SDL_GetTicks();
    while(preview || SDL_GetTicks()-start<8000) {
        while(SDL_PollEvent(&ev))
            if (ev.type == SDL_QUIT ||
                (ev.type == SDL_KEYDOWN && (!preview || ev.key.keysym.sym == SDLK_ESCAPE)) ||
                (!preview && ev.type == SDL_JOYBUTTONDOWN)) goto done;
        SDL_Delay(20);
    }
done:
    SDL_Quit();
    return 0;
error:
    fprintf(stderr,"%s\n",SDL_GetError());
    SDL_Quit();
    return 1;
}
