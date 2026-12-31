#include "raylib.h"
#include "raymath.h"
#include <emscripten/emscripten.h>
#include <emscripten/html5.h>

#define GLSL_VERSION 100
#define CANVAS_SELECTOR "#moon-canvas"

static const int screen_height = 1280;
static const int screen_width = screen_height; // two variables cause I think it's cleaner and more verbose
static const char window_title[] = "zzzzzz.ing";

static Camera3D cam = {
    .fovy = 90,
    .position = (Vector3){0, 0, 2},
    .projection = CAMERA_PERSPECTIVE,
    .target = (Vector3){0, 0, 0},
    .up = (Vector3){0, 1, 0},
};
static Texture2D moon_tex;
static Shader shader;
static Model moon;
static RenderTexture2D target;
static int resolution_location;
static int canvas_width = screen_width;
static int canvas_height = screen_height;
static float moon_angle = 0.0f;
static Vector3 moon_axis = {0.0f, 1.0f, 0.116f}; // ~6.7 degree axial tilt

static void resize_canvas(void) {
    double css_width, css_height;
    if (emscripten_get_element_css_size(CANVAS_SELECTOR, &css_width, &css_height) != EMSCRIPTEN_RESULT_SUCCESS) return;
    if (css_width <= 0.0 || css_height <= 0.0) return;

    double dpr = emscripten_get_device_pixel_ratio();
    int width = (int)(css_width * dpr + 0.5);
    int height = (int)(css_height * dpr + 0.5);
    if (width < 1) width = 1;
    if (height < 1) height = 1;
    if (width == canvas_width && height == canvas_height) return;

    SetWindowSize(width, height);
    canvas_width = width;
    canvas_height = height;

    UnloadRenderTexture(target);
    target = LoadRenderTexture(width, height);

    float resolution[2] = {(float)width, (float)height};
    SetShaderValue(shader, resolution_location, resolution, SHADER_UNIFORM_VEC2);
}

static void frame(void) {
    resize_canvas();

    moon_angle += 2.5f * GetFrameTime();

    BeginTextureMode(target);
        ClearBackground(BLACK);
        BeginMode3D(cam);
            DrawModelEx(moon, (Vector3){0, 0, 0}, moon_axis, moon_angle, (Vector3){1, 1, 1}, WHITE);
        EndMode3D();
    EndTextureMode();

    BeginDrawing();
        ClearBackground(BLACK);
        BeginShaderMode(shader);
            DrawTextureRec(target.texture,
                (Rectangle){0, 0, (float)target.texture.width, -(float)target.texture.height},
                (Vector2){0, 0}, WHITE);
        EndShaderMode();
    EndDrawing();
}

int main() {
    InitWindow(screen_width, screen_height, window_title);

    moon_tex = LoadTexture("2k_moon.jpg");
    shader = LoadShader(0, TextFormat("resources/shaders/glsl%i/dither.fs", GLSL_VERSION));

    resolution_location = GetShaderLocation(shader, "resolution");
    float resolution[2] = {(float)screen_width, (float)screen_height};
    SetShaderValue(shader, resolution_location, resolution, SHADER_UNIFORM_VEC2);

    int dither_scale_location = GetShaderLocation(shader, "dither_scale");
    float dither_scale = 1.25f;
    SetShaderValue(shader, dither_scale_location, &dither_scale, SHADER_UNIFORM_FLOAT);

    Mesh sphere = GenMeshSphere(1.0f, 32, 32);
    // raylib's sphere has U = latitude, V = longitude; swap for an equirectangular map
    for (int i = 0; i < sphere.vertexCount; i++) {
        float u = sphere.texcoords[2*i];
        sphere.texcoords[2*i] = sphere.texcoords[2*i + 1];
        sphere.texcoords[2*i + 1] = u;
    }
    UpdateMeshBuffer(sphere, 1, sphere.texcoords, sphere.vertexCount * 2 * sizeof(float), 0);
    moon = LoadModelFromMesh(sphere);
    // raylib's sphere has its poles on Z; rotate them onto Y so the spin axis is the pole axis
    moon.transform = MatrixRotateX(-90.0f * DEG2RAD);
    moon.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = moon_tex;

    target = LoadRenderTexture(screen_width, screen_height);

    emscripten_set_main_loop(frame, 0, 1);

    return 0;
}
