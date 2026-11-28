#include "raylib.h"
#include "rlgl.h"
#include "raymath.h"
#include "rcamera.h"
#include <math.h>

#ifdef PLATFORM_WEB
#include <emscripten/emscripten.h>
#endif

/* from raylib's rcamera.h */
void CameraYaw(Camera *camera, float angle, bool rotateAroundTarget);
void CameraPitch(Camera *camera, float angle, bool lockView, bool rotateAroundTarget, bool rotateUp);
void CameraMoveToTarget(Camera *camera, float delta);

typedef struct {
    /* all parameters are taken from wikipedia
     */

    /* general parameters */
    float equatorial_radius; // units of 10000km
    float polar_radius;
    float oblateness; /* ignored for now */
    Vector3 orbital_position;

    /* rotation/spin */
    float rotation_period; // seconds
    float rotation_phase;
    Vector3 rotation_angle;

    /* magnetic field */
    float dipole_tilt;           // angle between spin axis and dipole axis
    float dipole_tilt_longitude; // east longitude the dipole tilts toward
    float magnetic_axis_offset_distance;
    /* in planet radii, planet frame: z = spin axis, x = longitude 0,
     * y = 90 deg east */
    Vector3 magnetic_axis_offset;

    /* visual */
    const char *texture_path;
    Texture2D texture;
    Model model;
} Planet;

typedef struct {
    int size;
    const char *texture_path;
    Texture2D texture;
    Model model;
} SkyBackground;

static Camera camera = {
    .position = {15.0f, 4.0f, 10.0f},
    .target = {0.0f, 0.0f, 0.0f},
    .up = {0.0f, 1.0f, 0.0f},
    .fovy = 45.0f,
    .projection = CAMERA_PERSPECTIVE,
};

static Planet neptune = {
    .equatorial_radius = 2.4764,
    .polar_radius = 2.4341,
    .oblateness = 0.01708,
    .rotation_period = 57479,
    .rotation_phase = 0.0f,
    .rotation_angle = {28.32f, 0, 0},
    .dipole_tilt = 47.00,
    .dipole_tilt_longitude = 360.0f - 72.0f, // 72 deg west
    .magnetic_axis_offset = {0.17f, 0.46f, -0.24f},
    .magnetic_axis_offset_distance = 0.55f,
    .texture_path = "assets/2k_neptune.png",
};

static Planet uranus = {
    .equatorial_radius = 2.5556,
    .polar_radius = 2.4968,
    .oblateness = 0.0229,
    .rotation_period = 62040,
    .rotation_phase = 0.0f,
    .rotation_angle = {97.8f, 0, 0},
    .dipole_tilt = 59.00,
    .dipole_tilt_longitude = 47.7f,
    .magnetic_axis_offset = {-0.02f, 0.02f, -0.31f},
    .magnetic_axis_offset_distance = 0.31f,
    .texture_path = "assets/2k_uranus.png",
};

static SkyBackground background = {
    .texture_path = "assets/2k_stars_milky_way.png",
    .size = 100,
};

static float sim_time_scale = 3600;

static Vector3 field_line_vec(float phi, float theta, float L, float radius) {
    float r = L * radius * (sinf(theta) * sinf(theta));
    return (Vector3){
        r * sinf(theta) * cosf(phi),
        r * cosf(theta),
        r * sinf(theta) * sinf(phi),
    };
}

static void update_orbit_camera() {
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        Vector2 d = GetMouseDelta();
        d.x *= 0.001;
        d.y *= 0.001;
        CameraYaw(&camera, -d.x, true);
        CameraPitch(&camera, d.y, true, true, false);
    }
    CameraMoveToTarget(&camera, -GetMouseWheelMove() * 0.5);
}

static void load_planet(Planet *p) {
    p->texture = LoadTexture(p->texture_path);
    // mesh with uv coordinates
    Mesh m = GenMeshSphere(p->equatorial_radius, 32, 32);

    // swap uv coordinates
    for (int i = 0; i < m.vertexCount; i++) {
        float tmp = m.texcoords[2*i];
        // u                 v
        m.texcoords[2*i] = m.texcoords[2*i+1];
        m.texcoords[2*i+1] = tmp;
    }
    UpdateMeshBuffer(m, 1, m.texcoords, m.vertexCount * 2 * sizeof(float), 0);

    p->model = LoadModelFromMesh(m);
    p->model.transform = MatrixRotateX(-90 * DEG2RAD); // for alignment
    // attach texture to model
    p->model.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = p->texture;
}

static void load_background(SkyBackground *b) {
    b->texture = LoadTexture(b->texture_path);

    Mesh m = GenMeshSphere(b->size, 16, 16);

    for (int i = 0; i < m.vertexCount; i++) {
        float tmp = m.texcoords[2*i];
        // u                 v
        m.texcoords[2*i] = m.texcoords[2*i+1] + 1; // +1 to flip it cause we are inside the mesh
        m.texcoords[2*i+1] = tmp;
    }
    UpdateMeshBuffer(m, 1, m.texcoords, m.vertexCount * 2 * sizeof(float), 0);

    b->model = LoadModelFromMesh(m);
    b->model.transform = MatrixRotateX(-90 * DEG2RAD);
    b->model.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = b->texture;
}

void DrawBackground(Camera3D *camera, SkyBackground *b) {
    rlDisableBackfaceCulling();
    rlDisableDepthMask();
    DrawModel(b->model, camera->position, 1, WHITE);
    rlEnableDepthMask();
    rlEnableBackfaceCulling();
}

void DrawPlanet(Planet *p) {
    float axislen =
        p->equatorial_radius * 1.6f; // for lines to stick out the planet
    rlPushMatrix();
    rlTranslatef(p->orbital_position.x, p->orbital_position.y,
                 p->orbital_position.z);
    rlRotatef(p->rotation_angle.x, 1.0f, 0.0f,
              0.0f); // fixed axial tilt for now

    /* geographic poles */
    DrawLine3D((Vector3){0, 0, 0}, (Vector3){0, axislen, 0}, GREEN);
    DrawLine3D((Vector3){0, 0, 0}, (Vector3){0, -axislen, 0}, SKYBLUE);

    rlRotatef(p->rotation_phase, 0.0f, 1.0f, 0.0f);

    // draw the planet
    DrawModel(p->model, (Vector3){0, 0, 0}, 1, WHITE);

    rlPushMatrix();
    /* calculate position of the dipole-dipole line through the correct offset
    from the planet core */
    /* planet frame -> raylib frame: (x, y, z) -> (x, z, -y), so the planet's
     * spin axis (z) lands on raylib's y; still right-handed */
    rlTranslatef(p->magnetic_axis_offset.x * p->equatorial_radius,
                 p->magnetic_axis_offset.z * p->equatorial_radius,
                 -p->magnetic_axis_offset.y * p->equatorial_radius);
    /* rlgl applies these to the line bottom-up: first tilt +y toward +x
     * (longitude 0), then swing that around the spin axis to the right
     * longitude (rotating +x about +y by L lands on east longitude L) */
    rlRotatef(p->dipole_tilt_longitude, 0.0f, 1.0f, 0.0f);
    rlRotatef(-p->dipole_tilt, 0.0f, 0.0f, 1.0f);

    DrawLine3D((Vector3){0, -axislen, 0}, (Vector3){0, axislen, 0}, RED);

    /*============ field lines ============*/
    const float shells[] = {1.5f, 2.0f, 3.0f, 5.0f}; // L, in planet radii
    const int nshells = sizeof shells / sizeof shells[0];
    const int ncopies = 8;  // copies around the dipole axis
    const int npoints = 64; // points along one line
    Vector3 fieldlines[64];

    for (int s = 0; s < nshells; s++) {
        for (int j = 0; j < ncopies; j++) {
            float phi = j * 2 * PI / ncopies;

            for (int i = 0; i < npoints; i++) {
                float theta = i * PI / (npoints - 1); // 0 .. PI inclusive
                fieldlines[i] =
                    field_line_vec(phi, theta, shells[s], p->equatorial_radius);
            }

            for (int i = 0; i < npoints - 1; i++) {
                DrawLine3D(fieldlines[i], fieldlines[i + 1], YELLOW);
            }
        }
    }

    rlPopMatrix();
    rlPopMatrix();

    /* line along orbit */
    DrawLine3D((Vector3){-2.0f * p->equatorial_radius, 0, 0},
               (Vector3){2.0f * p->equatorial_radius, 0, 0}, WHITE);
    /* arrow */
    DrawCylinderEx((Vector3){2.0f * p->equatorial_radius, 0, 0},
                   (Vector3){2.5f * p->equatorial_radius, 0, 0}, 0.12f, 0.0f,
                   12, WHITE); // orbit direction
}

/* flat grid in the XZ plane (y = 0), centred on the origin.
 * xsize/zsize: total extent, xslices/zslices: number of cells along each axis
 */
void DrawGrid3D(float xsize, float zsize, int xslices, int zslices) {
    if (xslices <= 0 || zslices <= 0)
        return;

    float hx = xsize / 2.0f, hz = zsize / 2.0f;
    float dx = xsize / xslices, dz = zsize / zslices;
    Color c = {50, 50, 50, 255};

    // lines running along z, stepping in x
    for (int i = 0; i <= xslices; i++) {
        float x = -hx + i * dx;
        DrawLine3D((Vector3){x, 0, -hz}, (Vector3){x, 0, hz}, c);
    }
    // lines running along x, stepping in z
    for (int j = 0; j <= zslices; j++) {
        float z = -hz + j * dz;
        DrawLine3D((Vector3){-hx, 0, z}, (Vector3){hx, 0, z}, c);
    }
}

/* JS helpers */
#ifdef PLATFORM_WEB
static Planet *planets[] = {&uranus, &neptune};
static int target_planet = 0;

// pass unsguend int to only need larger than check - unsigned wraps around
EMSCRIPTEN_KEEPALIVE
void set_planet(unsigned int id) {
    if (id >= sizeof(planets) / sizeof(planets[0])) {
        return;
    }
    target_planet = id;
}
#endif

static void frame(void) {
    float ft = GetFrameTime();
    neptune.rotation_phase +=
        360 * ft * sim_time_scale / neptune.rotation_period;
    uranus.rotation_phase += 360 * ft * sim_time_scale / uranus.rotation_period;
    /* keep rotation between 0 and 360 degrees */
    neptune.rotation_phase = fmodf(neptune.rotation_phase, 360.0f);
    uranus.rotation_phase = fmodf(uranus.rotation_phase, 360.0f);

    BeginDrawing();
    ClearBackground(BLACK);
    BeginMode3D(camera);

    DrawGrid3D(20.0f, 20.0f, 20, 20);

    DrawBackground(&camera, &background);

#ifdef PLATFORM_WEB
    // JS glue continuation
    DrawPlanet(planets[target_planet]);
    update_orbit_camera();
#else
    // DrawPlanet(&neptune);
    DrawPlanet(&uranus);
#endif

    EndMode3D();
    EndDrawing();
}

int main(void) {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
#ifdef PLATFORM_WEB
    int w = EM_ASM_INT({ return window.innerWidth; });
    int h = EM_ASM_INT({ return window.innerHeight; });
#else
    int w = 800;
    int h = 600;
#endif
    InitWindow(w, h, "magnetic field");

    load_planet(&uranus);
    load_planet(&neptune);

    load_background(&background);

#ifdef PLATFORM_WEB
    // the browser drives the loop instead
    emscripten_set_main_loop(frame, 0, 1);
#else
    while (!WindowShouldClose())
        frame();
#endif
    UnloadModel(uranus.model);
    UnloadModel(neptune.model);
    UnloadModel(background.model);

    UnloadTexture(uranus.texture);
    UnloadTexture(neptune.texture);
    UnloadTexture(background.texture);

    CloseWindow();
    return 0;
}
