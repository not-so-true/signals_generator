// Simple SDL2 app: draw a single-valued function sampled at 100 x-positions.
// Constraints implemented:
//  - Exactly one y per x (100 samples). You cannot set two points for the same x.
//  - Progression is left-to-right: after setting column k, the next point must be at column k+1.
//  - Undo (U) clears the last point; Reset (R) clears all; Save (S) writes CSV y[100] in [0,1] to y.csv.
//  - ESC or window close quits.
//
// Build (Linux/macOS):
//   cc function_drawer_sdl2.c -o function_drawer_sdl2 `sdl2-config --cflags --libs`
// If sdl2-config isn't available, try:
//   cc function_drawer_sdl2.c -o function_drawer_sdl2 -I/usr/include/SDL2 -D_THREAD_SAFE -lSDL2
// Windows (MSYS2/MinGW):
//   pacman -S mingw-w64-x86_64-SDL2
//   gcc function_drawer_sdl2.c -o function_drawer_sdl2.exe `sdl2-config --cflags --libs`
//
// Controls:
//   Left mouse: set the current column's y when your cursor is inside that column.
//   S: save to y.csv and also print the 1x100 matrix to stdout as CSV.
//   U: undo last point.
//   R: reset all points.
//   ESC: quit.

#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>
#endif

#define N_COLS 100
// proporcja okna 16:9
#define WIN_W  1060
#define WIN_H  600

#ifdef _WIN32
static HANDLE hSerial = INVALID_HANDLE_VALUE;
#else
static int fd = -1;
#endif

static float samples[N_COLS];   // y in [0,1]; NAN means unset
static int   set_flags[N_COLS]; // 0 unset, 1 set
static int   next_col = 0;      // next column index to fill (0..N_COLS)

static void reset_samples(void) {
    for (int i = 0; i < N_COLS; ++i) {
        samples[i] = NAN;
        set_flags[i] = 0;
    }
    next_col = 0;
}

static void undo_last(void) {
    if (next_col <= 0) return;
    int idx = next_col - 1;
    samples[idx] = NAN;
    set_flags[idx] = 0;
    next_col = idx;
}

static void save_csv(const char* path) {
    FILE* f = fopen(path, "w");
    if (!f) {
        fprintf(stderr, "Failed to open %s for writing\n", path);
        return;
    }
    // If some points are unset, write empty entries for them.
    for (int i = 0; i < N_COLS; ++i) {
        if (i) { fputc(',', f); }
        if (set_flags[i]) {
            fprintf(f, "%.6f", samples[i]);
        }
    }
    fputc('\n', f);
    fclose(f);

    // Also print to stdout for convenience
    for (int i = 0; i < N_COLS; ++i) {
        if (i) { printf(","); }
        if (set_flags[i]) printf("%.6f", samples[i]);
    }
    printf("\n");
    fflush(stdout);
    fprintf(stderr, "Saved %d/%d samples to %s\n", next_col, N_COLS, path);
}

static int col_from_x(int x, int win_w) {
    if (x < 0) x = 0; if (x >= win_w) x = win_w - 1;
    int c = (int)((long long)x * N_COLS / win_w);
    if (c < 0) c = 0; if (c >= N_COLS) c = N_COLS - 1;
    return c;
}

static float yvalue_from_y(int y, int win_h) {
    if (y < 0) y = 0; if (y >= win_h) y = win_h - 1;
    float v = 1.0f - (float)y / (float)(win_h - 1); // top=1, bottom=0
    if (v < 0) v = 0; if (v > 1) v = 1;
    return v;
}

static void draw_grid(SDL_Renderer* r, int w, int h) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);

    // Background
    SDL_SetRenderDrawColor(r, 245, 246, 248, 255);
    SDL_RenderClear(r);

    // Vertical grid lines per column
    SDL_SetRenderDrawColor(r, 220, 224, 230, 255);
    for (int i = 0; i <= N_COLS; ++i) {
        int x = (int)((long long)i * w / N_COLS);
        SDL_RenderDrawLine(r, x, 0, x, h);
    }

    // Horizontal guide lines (10)
    for (int j = 0; j <= 20; ++j) {
        int y = (int)((long long)j * h / 20);
        
        if (j == 10) {
            // Linia środkowa (wartość 0.5) - ciemniejsza i wyraźniejsza
            SDL_SetRenderDrawColor(r, 160, 170, 185, 255);
            SDL_RenderDrawLine(r, 0, y, w, y);
            // Dodajemy drugą linię obok, żeby była o 1px grubsza i lepiej widoczna
            SDL_RenderDrawLine(r, 0, y + 1, w, y + 1);
        } else {
            // Zwykłe linie siatki
            SDL_SetRenderDrawColor(r, 220, 224, 230, 255);
            SDL_RenderDrawLine(r, 0, y, w, y);
        }
    }
}

static void draw_samples(SDL_Renderer* r, int w, int h) {
    // Draw filled circles/points and connecting line
    // Line first
    SDL_SetRenderDrawColor(r, 40, 120, 255, 255);
    int prev_set = -1;
    for (int i = 0; i < N_COLS; ++i) {
        if (!set_flags[i]) continue;
        int x = (int)((i + 0.5) * (double)w / N_COLS);
        int y = (int)((1.0 - samples[i]) * (double)(h - 1));
        if (prev_set >= 0) {
            int x0 = (int)((prev_set + 0.5) * (double)w / N_COLS);
            int y0 = (int)((1.0 - samples[prev_set]) * (double)(h - 1));
            SDL_RenderDrawLine(r, x0, y0, x, y);
        }
        prev_set = i;
    }

    // Points
    SDL_SetRenderDrawColor(r, 20, 20, 20, 255);
    for (int i = 0; i < N_COLS; ++i) {
        if (!set_flags[i]) continue;
        int x = (int)((i + 0.5) * (double)w / N_COLS);
        int y = (int)((1.0 - samples[i]) * (double)(h - 1));
        SDL_Rect rect = { x - 3, y - 3, 6, 6 };
        SDL_RenderFillRect(r, &rect);
    }

    // Highlight next required column
    if (next_col < N_COLS) {
        SDL_SetRenderDrawColor(r, 255, 170, 0, 60);
        int x0 = (int)((long long)next_col * w / N_COLS);
        int x1 = (int)((long long)(next_col + 1) * w / N_COLS);
        SDL_Rect hi = { x0, 0, x1 - x0, h };
        SDL_RenderFillRect(r, &hi);
    }
}

static void send_to_mcu() {
#ifdef _WIN32
    if (hSerial == INVALID_HANDLE_VALUE) {
        fprintf(stderr, "Port nie jest otwarty!\n");
        return;
    }
    uint16_t raw_samples[N_COLS];
    for (int i = 0; i < N_COLS; i++) {
        float val = set_flags[i] ? samples[i] : 0.5f;
        raw_samples[i] = (uint16_t)((val - 0.5f) * 2400.0f + 1500.0f);
    }
    DWORD bytesWritten;
    WriteFile(hSerial, raw_samples, sizeof(raw_samples), &bytesWritten, NULL);
    printf("[PC] -> Wysłano %d próbek\n", N_COLS);
#endif
}

static void init_uart(const char* port_name) {
#ifdef _WIN32
    hSerial = CreateFile(port_name, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hSerial == INVALID_HANDLE_VALUE) return;

    DCB dcb = {0};
    dcb.DCBlength = sizeof(dcb);
    GetCommState(hSerial, &dcb);
    dcb.BaudRate = CBR_115200;
    dcb.ByteSize = 8;
    dcb.StopBits = ONESTOPBIT;
    dcb.Parity = NOPARITY;
    SetCommState(hSerial, &dcb);

    COMMTIMEOUTS timeouts = {0};
    timeouts.ReadIntervalTimeout = MAXDWORD; // Nie czekaj na dane
    timeouts.ReadTotalTimeoutMultiplier = 0;
    timeouts.ReadTotalTimeoutConstant = 0;
    SetCommTimeouts(hSerial, &timeouts);
#endif
}

static void poll_uart_logs() {
#ifdef _WIN32
    if (hSerial == INVALID_HANDLE_VALUE) return;
    char buf[128];
    DWORD bytesRead;
    if (ReadFile(hSerial, buf, sizeof(buf) - 1, &bytesRead, NULL) && bytesRead > 0) {
        buf[bytesRead] = '\0';
        printf("[STM32] -> %s", buf);
        fflush(stdout);
    }
#endif
}

int main(int argc, char** argv) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_Window* win = SDL_CreateWindow(
        "Function Drawer (100 samples)",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        WIN_W, WIN_H,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE
    );
    if (!win) {
        fprintf(stderr, "CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_Renderer* ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
	
	SDL_ShowSimpleMessageBox(
    SDL_MESSAGEBOX_INFORMATION,
    "Controls Instruction",
    "How to use:\n"
    "- LEFT MOUSE: Draw signal (point by point)\n"
    "- U: Undo last point\n"
    "- R: Reset all points\n"
    "- S: Save to CSV and Send to MCU\n"
    "- ESC: Quit",
    win
	);

    if (!ren) {
        fprintf(stderr, "CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }

    reset_samples();

    int running = 1;
    int mouse_down = 0;

	init_uart("\\\\.\\COM6"); 
    while (running) {
		poll_uart_logs();
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) {
                running = 0;
            } else if (e.type == SDL_KEYDOWN) {
                SDL_Keycode k = e.key.keysym.sym;
                if (k == SDLK_ESCAPE) running = 0;
                else if (k == SDLK_s) {
					save_csv("y.csv");
					send_to_mcu();		//port
				}
                else if (k == SDLK_r) reset_samples();
                else if (k == SDLK_u) undo_last();
            } else if (e.type == SDL_MOUSEBUTTONDOWN) {
                if (e.button.button == SDL_BUTTON_LEFT) {
                    mouse_down = 1;
                }
            } else if (e.type == SDL_MOUSEBUTTONUP) {
                if (e.button.button == SDL_BUTTON_LEFT) {
                    mouse_down = 0;
                }
            }
        }

        int w, h; SDL_GetWindowSize(win, &w, &h);

        if (mouse_down && next_col < N_COLS) {
            int mx, my; SDL_GetMouseState(&mx, &my);
            int col = col_from_x(mx, w);
            if (col == next_col && !set_flags[col]) {
                float v = yvalue_from_y(my, h);
                samples[col] = v;
                set_flags[col] = 1;
                next_col = col + 1; // enforce left-to-right progression
            }
        }

        draw_grid(ren, w, h);
        draw_samples(ren, w, h);

        // Footer text via primitive bar indicating progress
        SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
        SDL_Rect progress_bg = {0, h - 8, w, 8};
        SDL_SetRenderDrawColor(ren, 210, 214, 220, 255);
        SDL_RenderFillRect(ren, &progress_bg);
        SDL_Rect progress_fg = {0, h - 8, (int)((long long)w * next_col / N_COLS), 8};
        SDL_SetRenderDrawColor(ren, 40, 120, 255, 255);
        SDL_RenderFillRect(ren, &progress_fg);

        SDL_RenderPresent(ren);
    }
	#ifdef _WIN32
    if (hSerial != INVALID_HANDLE_VALUE) CloseHandle(hSerial);
	#endif

    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
