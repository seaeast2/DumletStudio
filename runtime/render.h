#include <stdint.h>
enum { WIDTH=320, HEIGHT=240 };
extern uint16_t pixels[HEIGHT][WIDTH];
int load_level(const char *path);
void draw_frame(int a, int b, int c);
// Motion groups 0..2 retain the original static, sprite and drift behavior.
enum { GROUPS=32 };
typedef struct { int x,y; } Offset;
extern Offset offsets[GROUPS];
