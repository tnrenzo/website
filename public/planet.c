#include <math.h>
#include <raylib.h>
#include <raymath.h>
#include <emscripten/emscripten.h>
#include <emscripten/html5.h>

#include "planet_config.h"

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
static Shader shader;
static RenderTexture2D target;
static int resolution_location;
static int canvas_width = screen_width;
static int canvas_height = screen_height;

Color background = BLACK;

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

static void load_body(celestial_body *body) {
    float tilt_rad = body->tilt * DEG2RAD;
    body->axis = (Vector3){0.0f, cosf(tilt_rad), sinf(tilt_rad)};
    body->texture = LoadTexture(body->texture_path);

    Mesh sphere = GenMeshSphere(1.0f, 32, 32);
    // raylib's sphere has U = latitude, V = longitude; swap for an equirectangular map
    for (int i = 0; i < sphere.vertexCount; i++) {
        float u = sphere.texcoords[2*i];
        sphere.texcoords[2*i] = sphere.texcoords[2*i + 1];
        sphere.texcoords[2*i + 1] = u;
    }
    UpdateMeshBuffer(sphere, 1, sphere.texcoords, sphere.vertexCount * 2 * sizeof(float), 0);
    body->model = LoadModelFromMesh(sphere);
    // raylib's sphere has its poles on Z; rotate them onto Y so the spin axis is the pole axis
    body->model.transform = MatrixRotateX(-90.0f * DEG2RAD);
    body->model.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = body->texture;
}

static celestial_body *bodies[] = {
    &mercury,
    &venus,
    &earth,
    &moon,
    &mars,
    &jupiter,
    &saturn,
    &uranus,
    &neptune,
};
static unsigned int target_body = 3; /* moon; order matches .planet-dot in index.html */

EMSCRIPTEN_KEEPALIVE
void set_planet(unsigned int id) {
    if (id >= sizeof(bodies) / sizeof(bodies[0])) {
        return;
    }
    if (bodies[id]->model.meshCount == 0) {
        return;
    }
    target_body = id;
}

EMSCRIPTEN_KEEPALIVE
void set_background(int light) {
    background = light ? WHITE : BLACK;
}

static void frame(void) {
    resize_canvas();

    celestial_body *body = bodies[target_body];
    body->angle += 2.5f * GetFrameTime();
    fmodf(body->angle, 360.0f);

    BeginTextureMode(target);
        ClearBackground(background);
        BeginMode3D(cam);
            DrawModelEx(body->model, (Vector3){0, 0, 0}, body->axis, body->angle,
                        (Vector3){1.0f, 1.0f, 1.0f}, WHITE);
        EndMode3D();
    EndTextureMode();

    BeginDrawing();
        ClearBackground(background);
        BeginShaderMode(shader);
            DrawTextureRec(target.texture,
                (Rectangle){0, 0, (float)target.texture.width, -(float)target.texture.height},
                (Vector2){0, 0}, WHITE);
        EndShaderMode();
    EndDrawing();
}

int main() {
    InitWindow(screen_width, screen_height, window_title);

    for (unsigned int i = 0; i < sizeof(bodies) / sizeof(bodies[0]); i++) {
        load_body(bodies[i]);
    }
    shader = LoadShader(0, TextFormat("resources/shaders/glsl%i/dither.fs", GLSL_VERSION));

    resolution_location = GetShaderLocation(shader, "resolution");
    float resolution[2] = {(float)screen_width, (float)screen_height};
    SetShaderValue(shader, resolution_location, resolution, SHADER_UNIFORM_VEC2);

    int dither_scale_location = GetShaderLocation(shader, "dither_scale");
    float dither_scale = 1.0f;
    SetShaderValue(shader, dither_scale_location, &dither_scale, SHADER_UNIFORM_FLOAT);

    target = LoadRenderTexture(screen_width, screen_height);

    emscripten_set_main_loop(frame, 0, 1);

    return 0;
}
