#include <stdint.h>

/* Thin GLFW input adapter, following Tiled's callback-chaining pattern.
 * The GUI owns one live window; install after InitWindow and uninstall before
 * CloseWindow, on the same thread. Raylib retains all of its keyboard handling.
 * Only a bounded paste-request flag crosses to Til, not a closure or key buffer.
 */
typedef struct GLFWwindow GLFWwindow;
typedef void (*KeyCallback)(GLFWwindow *, int, int, int, int);
extern GLFWwindow *glfwGetCurrentContext(void);
extern KeyCallback glfwSetKeyCallback(GLFWwindow *, KeyCallback);

static GLFWwindow *owner;
static KeyCallback previous_key_callback;
static int paste_requested;

static void key_callback(GLFWwindow *window, int key, int scancode,
    int action, int mods) {
    if (previous_key_callback) previous_key_callback(window, key, scancode, action, mods);
    /* GLFW KEY_V=86, PRESS=1, MOD_CONTROL=2. The Control key can be released
     * before the GUI polls its next frame, or pressed before focus was gained.
     * The event's modifier mask is the authority for this chord.
     */
    if (window == owner && key == 86 && action == 1 && (mods & 2)) paste_requested = 1;
}

int32_t nostril_input_install(void) {
    GLFWwindow *window = glfwGetCurrentContext();
    if (!window || (owner && owner != window)) return 0;
    if (owner == window) return 1;
    owner = window;
    previous_key_callback = glfwSetKeyCallback(window, key_callback);
    paste_requested = 0;
    return 1;
}

int32_t nostril_input_take_paste(void) {
    int requested = paste_requested;
    paste_requested = 0;
    return requested;
}

void nostril_input_uninstall(void) {
    if (owner) glfwSetKeyCallback(owner, previous_key_callback);
    owner = 0;
    previous_key_callback = 0;
    paste_requested = 0;
}
