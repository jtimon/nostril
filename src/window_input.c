#include <stdint.h>

/* Thin GLFW input adapter, following Tiled's callback-chaining pattern.
 * The GUI owns one live window; install after InitWindow and uninstall before
 * CloseWindow, on the same thread. Raylib retains all of its keyboard handling.
 * Only bounded paste/click snapshots cross to Til, not closures or event buffers.
 */
typedef struct GLFWwindow GLFWwindow;
typedef void (*KeyCallback)(GLFWwindow *, int, int, int, int);
typedef void (*MouseCallback)(GLFWwindow *, int, int, int);
typedef void (*CursorCallback)(GLFWwindow *, double, double);
extern GLFWwindow *glfwGetCurrentContext(void);
extern KeyCallback glfwSetKeyCallback(GLFWwindow *, KeyCallback);
extern MouseCallback glfwSetMouseButtonCallback(GLFWwindow *, MouseCallback);
extern CursorCallback glfwSetCursorPosCallback(GLFWwindow *, CursorCallback);
extern void glfwGetCursorPos(GLFWwindow *, double *, double *);

static GLFWwindow *owner;
static KeyCallback previous_key_callback;
static MouseCallback previous_mouse_callback;
static CursorCallback previous_cursor_callback;
static int paste_requested;
static int click_requested;
static double cursor_x, cursor_y;
static float click_x, click_y;

static void key_callback(GLFWwindow *window, int key, int scancode,
    int action, int mods) {
    if (previous_key_callback) previous_key_callback(window, key, scancode, action, mods);
    /* GLFW KEY_V=86, PRESS=1, MOD_CONTROL=2. The Control key can be released
     * before the GUI polls its next frame, or pressed before focus was gained.
     * The event's modifier mask is the authority for this chord.
     */
    if (window == owner && key == 86 && action == 1 && (mods & 2)) paste_requested = 1;
}

static void cursor_callback(GLFWwindow *window, double x, double y) {
    if (previous_cursor_callback) previous_cursor_callback(window, x, y);
    if (window == owner) { cursor_x = x; cursor_y = y; }
}

static void mouse_callback(GLFWwindow *window, int button, int action, int mods) {
    if (previous_mouse_callback) previous_mouse_callback(window, button, action, mods);
    if (window == owner && button == 0 && action == 1) {
        /* Keep coordinates from the ordered cursor events. Querying the live
         * pointer here could observe later motion already processed by X11.
         * These are GLFW window coordinates, matching raylib's unscaled mouse
         * coordinates used by this GUI (no SetMouseScale/Offset transforms).
         */
        click_x = (float)cursor_x;
        click_y = (float)cursor_y;
        click_requested = 1;
    }
}

int32_t nostril_input_install(void) {
    GLFWwindow *window = glfwGetCurrentContext();
    if (!window || (owner && owner != window)) return 0;
    if (owner == window) return 1;
    owner = window;
    previous_key_callback = glfwSetKeyCallback(window, key_callback);
    previous_mouse_callback = glfwSetMouseButtonCallback(window, mouse_callback);
    previous_cursor_callback = glfwSetCursorPosCallback(window, cursor_callback);
    glfwGetCursorPos(window, &cursor_x, &cursor_y);
    paste_requested = 0;
    click_requested = 0;
    return 1;
}

int32_t nostril_input_take_click(float *x, float *y) {
    if (!click_requested) return 0;
    *x = click_x;
    *y = click_y;
    click_requested = 0;
    return 1;
}

int32_t nostril_input_take_paste(void) {
    int requested = paste_requested;
    paste_requested = 0;
    return requested;
}

void nostril_input_uninstall(void) {
    if (owner) {
        glfwSetKeyCallback(owner, previous_key_callback);
        glfwSetMouseButtonCallback(owner, previous_mouse_callback);
        glfwSetCursorPosCallback(owner, previous_cursor_callback);
    }
    owner = 0;
    previous_key_callback = 0;
    previous_mouse_callback = 0;
    previous_cursor_callback = 0;
    paste_requested = 0;
    click_requested = 0;
}
