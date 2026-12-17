#include "raylib.h"
#include "rlgl.h"
#include "raymath.h"
#include "rcamera.h"
#include <math.h>

#ifdef PLATFORM_WEB
#include <emscripten/emscripten.h>
#endif

#define AU_UNITS 14960.0f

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
    float B0;       // equatorial surface field in tesla
    float sun_distance; 
    float magnetopause; // in planet radii

    /* visual */
    const char *texture_path;
    Texture2D texture;
    Model model;

    /*rings (saturn only for now)*/
    float ring_inner;
    float ring_outer;
    const char *ring_texture_path;
    Texture2D ring_texture;
    Model ring_model;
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
    .B0 = 1.42e-5f,        // 0.142 G
    .sun_distance = 30.07f, // semi-major axis, AU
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
    .B0 = 2.3e-5f,          // 0.23 G
    .sun_distance = 19.19f, // semi-major axis, AU
    .magnetopause = 18, // voyager measured 18, we calculate 25
    .texture_path = "assets/2k_uranus.png",
};

static Planet jupiter = {
    .equatorial_radius = 7.1488,
    .polar_radius = 6.6842,
    .rotation_period = 35733,
    .rotation_phase = 0.0f,
    .rotation_angle = {3.13f, 0, 0},
    .dipole_tilt = 10.31,
    .dipole_tilt_longitude = 200.0f,
    .magnetic_axis_offset = {0, 0, 0},
    .magnetic_axis_offset_distance = 0.0f,
    .B0 = 4.17e-4f,
    .sun_distance = 5.2f,
    .magnetopause = 63, // Io has an effect on magneotpause so we set it
    .texture_path = "assets/2k_jupiter.png",
};

static Planet saturn = {
    .equatorial_radius = 6.0268f,
    .polar_radius = 5.4364f,
    .rotation_period = 37956,
    .rotation_phase = 0.0f,
    .rotation_angle = {26.73f, 0, 0},
    .dipole_tilt = 0.01,
    .magnetic_axis_offset = {0, 0, 0},
    .magnetic_axis_offset_distance = 0.0f,
    .B0 = 2.1e-5f,
    .sun_distance = 9.58f,
    .texture_path = "assets/2k_saturn.png",
    .ring_inner = 7.45f,
    .ring_outer = 13.68f,
    .ring_texture_path = "assets/2k_saturn_ring_alpha.png",
};

static Planet sun = {
    .equatorial_radius = 69.5500f,
    .sun_distance = 0,
    .rotation_period = 2193000, // based on carrington standart
    .texture_path = "assets/2k_sun.png",
};

static SkyBackground background = {
    .texture_path = "assets/2k_stars_milky_way.png",
    .size = 200000,
};

static float sim_time_scale = 1800;  // 30 min/s, keep in sync with DEFAULT_SPEED in script.js

static bool draw_field_lines = true;

static void place(Planet *p) {
    p->orbital_position = (Vector3){ p->sun_distance * AU_UNITS, 0, 0 };
}

static void focus_camera(const Planet *p) {
    camera.target = p->orbital_position;
    float r = p->equatorial_radius;
    camera.position = Vector3Add(p->orbital_position, (Vector3){ 3*r, r, 2*r });
}

static Vector3 field_line_vec(float phi, float theta, float L, float radius) {
    float r = L * radius * (sinf(theta) * sinf(theta));
    return (Vector3){
        r * sinf(theta) * cosf(phi),
        r * cosf(theta),
        r * sinf(theta) * sinf(phi),
    };
}

static void update_orbit_camera(const Planet *p) {
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        Vector2 d = GetMouseDelta();
        d.x *= 0.001;
        d.y *= 0.001;
        CameraYaw(&camera, -d.x, true);
        CameraPitch(&camera, d.y, true, true, false);
    }

    /* zoom by a fixed percentage per wheel step, so it works both close to
     * the planet and out at the edge of Jupiter's magnetosphere */
    float dist = Vector3Distance(camera.position, camera.target);
    float delta = -GetMouseWheelMove() * 0.1f * dist;
    float min_dist = 1.2f * p->equatorial_radius; // don't zoom into the planet
    float max_dist = 0.8f * background.size;      // stay inside the sky sphere
    if (dist + delta < min_dist) delta = min_dist - dist;
    if (dist + delta > max_dist) delta = max_dist - dist;
    CameraMoveToTarget(&camera, delta);
}

Mesh gen_ring_mesh(float r0, float r1, int segments) {
    Mesh m = {0};
    m.vertexCount   = 2*(segments+1); // innter+outer per angle, +1 so the seam has UVs
    m.triangleCount = 2*segments;

    m.vertices  = RL_CALLOC(m.vertexCount * 3, sizeof(float));
    m.normals   = RL_CALLOC(m.vertexCount * 3, sizeof(float));
    m.texcoords = RL_CALLOC(m.vertexCount * 2, sizeof(float));
    m.indices   = RL_CALLOC(m.triangleCount * 3, sizeof(unsigned short));

    for (int i = 0; i <= segments; i++) {
        float a = 2 * PI * i / segments;
        float c = cosf(a), s = sinf(a);
        int in = 2 * i, out = 2 * i + 1; // vertex indices

        // inner vertex
        m.vertices[3*in + 0] = r0 * c;
        m.vertices[3*in + 1] = 0;
        m.vertices[3*in + 2] = r0 * s;
        m.texcoords[2*in + 0] = 0.0f;
        m.texcoords[2*in + 1] = 0.5f;
        m.normals[3*in + 1] = 1.0f;

        // outer vertex
        m.vertices[3*out + 0] = r1 * c;
        m.vertices[3*out + 1] = 0;
        m.vertices[3*out + 2] = r1 * s;
        m.texcoords[2*out + 0] = 1.0f;
        m.texcoords[2*out + 1] = 0.5f;
        m.normals[3*out + 1] = 1.0f;
    }

    for (int i = 0; i < segments; i++) {
        unsigned short in0 = 2 * i, out0 = 2 * i + 1;
        unsigned short in1 = 2 * i + 2, out1 = 2 * i + 3;
        // quad = two triangles
        m.indices[6*i + 0] = in0;
        m.indices[6*i + 1] = out0;
        m.indices[6*i + 2] = in1;
        m.indices[6*i + 3] = in1;
        m.indices[6*i + 4] = out0;
        m.indices[6*i + 5] = out1;
    }

    UploadMesh(&m, false); // copy to the GPU; false = static
    return m;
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

    if (p->ring_outer > 0)  {
        p->ring_texture = LoadTexture(p->ring_texture_path);
        p->ring_model = LoadModelFromMesh(gen_ring_mesh(p->ring_inner, p->ring_outer, 128));
        p->ring_model.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = p->ring_texture;
    }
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

static float magnetopause_standoff(const Planet *p) {
    if (p->magnetopause > 0) return p-> magnetopause;

    const float mu0 = 4e-7f * PI;
    const float m_p = 1.6726e-27f; // proton mass kg
    const float n1 = 5e6f; // solar wind, protons per m^3 at 1AU
    const float v = 4e5f;  // solar wind speed in m/s 

    float density = n1 / powf(p->sun_distance, 2);
    float rho = density * m_p;
    float dp = rho * powf(v, 2); // dynamic pressure
    return powf(2 * powf(p->B0, 2) / (mu0 * dp), 1.0f / 6.0f);
}

/* rR: distance from the dipole centre in planet radii,
 * theta: angle from the dipole axis */
static float dipole_B(float B0, float rR, float theta) {
    float c = cosf(theta);
    return B0 * powf(1 / rR, 3) * sqrtf(1 + 3 * c * c);
}

static Color field_color(float B) {
    const float Bmin = 1e-9f; // ~1 nT
    const float Bmax = 1e-3f; // 10 G

    float t = (log10(B) - log10(Bmin)) / (log10(Bmax) - log10(Bmin));
    if (t > 1) t = 1;
    if (t < 0) t = 0;
    
    return ColorLerp(GREEN, RED, t);
}

void DrawBackground(Camera3D *camera, SkyBackground *b) {
    rlDisableBackfaceCulling();
    rlDisableDepthMask();
    DrawModel(b->model, camera->position, 1, WHITE);
    rlEnableDepthMask();
    rlEnableBackfaceCulling();
}

void draw_rings(const Planet *p) {
    if (p->ring_outer <= 0) return;
    rlDisableBackfaceCulling();
    rlDisableDepthMask();
    DrawModel(p->ring_model, (Vector3){0, 0, 0}, 1.0f, WHITE);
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
    draw_rings(p);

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
    /* shells spaced geometrically from Lmin out to a fraction of the
     * magnetopause standoff; beyond that the solar wind deforms the field
     * and the pure dipole shape is wrong */
    if (draw_field_lines) {
        const float Lmin = 1.5f;
        const float Lmax = 0.6f * magnetopause_standoff(p);
        const int nshells = 6;
        const int ncopies = 8;  // copies around the dipole axis
        const int npoints = 64; // points along one line
        Vector3 fieldlines[64];

        for (int s = 0; s < nshells; s++) {
            float L = Lmin * powf(Lmax / Lmin, s / (float)(nshells - 1));
            /* the line leaves/enters the surface where L * sin^2(theta) = 1 */
            float theta0 = asinf(sqrtf(1.0f / L));
            float dtheta = (PI - 2 * theta0) / (npoints - 1);

            for (int j = 0; j < ncopies; j++) {
                float phi = j * 2 * PI / ncopies;

                for (int i = 0; i < npoints; i++) {
                    float theta = theta0 + i * dtheta; // theta0 .. PI - theta0
                    fieldlines[i] =
                        field_line_vec(phi, theta, L, p->equatorial_radius);
                }

                for (int i = 0; i < npoints - 1; i++) {
                    /* colour each segment by |B| at its midpoint */
                    float tm = theta0 + (i + 0.5f) * dtheta;
                    float rR = L * sinf(tm) * sinf(tm);
                    Color c = field_color(dipole_B(p->B0, rR, tm));
                    DrawLine3D(fieldlines[i], fieldlines[i + 1], c);
                }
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
static Planet *planets[] = {&uranus, &neptune, &jupiter, &saturn, &sun};
static int target_planet = 0;

// pass unsguend int to only need larger than check - unsigned wraps around
EMSCRIPTEN_KEEPALIVE
void set_planet(unsigned int id) {
    if (id >= sizeof(planets) / sizeof(planets[0])) {
        return;
    }
    target_planet = id;
    focus_camera(planets[target_planet]);
}

EMSCRIPTEN_KEEPALIVE
// s: simulated seconds per real second (1 = real time, max 3 h/s)
// written as !(in range) so NaN is rejected too (every comparison with NaN is false)
void set_simulation_speed(float s) {
    if (!(s >= 1.0f && s <= 10800.0f)) return;
    sim_time_scale = s;
}

EMSCRIPTEN_KEEPALIVE
void show_field_lines(bool show) {
    if (show) draw_field_lines = true;
    else draw_field_lines = false;
}
#endif

static void frame(void) {
    float ft = GetFrameTime();
    neptune.rotation_phase +=
        360 * ft * sim_time_scale / neptune.rotation_period;
    uranus.rotation_phase += 360 * ft * sim_time_scale / uranus.rotation_period;
    jupiter.rotation_phase += 360 * ft * sim_time_scale / jupiter.rotation_period;
    saturn.rotation_phase += 360 * ft * sim_time_scale / saturn.rotation_period;
    sun.rotation_phase += 360 * ft * sim_time_scale / sun.rotation_period;
    /* keep rotation between 0 and 360 degrees */
    neptune.rotation_phase = fmodf(neptune.rotation_phase, 360.0f);
    uranus.rotation_phase = fmodf(uranus.rotation_phase, 360.0f);
    jupiter.rotation_phase = fmodf(jupiter.rotation_phase, 360.0f);
    saturn.rotation_phase = fmodf(saturn.rotation_phase, 360.0f);
    sun.rotation_phase = fmodf(sun.rotation_phase, 360.0f);

    BeginDrawing();
    ClearBackground(BLACK);
    BeginMode3D(camera);

    DrawGrid3D(1e6f, 1e6f, 25, 25);

    DrawBackground(&camera, &background);

#ifdef PLATFORM_WEB
    // JS glue continuation
    DrawPlanet(planets[target_planet]);
    update_orbit_camera(planets[target_planet]);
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
    InitWindow(w, h, "magnetic field - zzzzzz.ing");
#else
    int w = 800;
    int h = 600;
    InitWindow(w, h, "magnetic field");
#endif
    rlSetClipPlanes(0.1, 1e6);

    load_planet(&uranus);
    place(&uranus);
    load_planet(&neptune);
    place(&neptune);
    load_planet(&jupiter);
    place(&jupiter);
    load_planet(&saturn);
    place(&saturn);
    load_planet(&sun);
    place(&sun);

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
    UnloadModel(jupiter.model);
    UnloadModel(saturn.model);
    UnloadModel(saturn.ring_model);

    UnloadModel(sun.model);
    UnloadModel(background.model);


    UnloadTexture(uranus.texture);
    UnloadTexture(neptune.texture);
    UnloadTexture(jupiter.texture);
    UnloadTexture(saturn.texture);
    UnloadTexture(saturn.texture);

    UnloadTexture(sun.texture);
    UnloadTexture(background.texture);

    CloseWindow();
    return 0;
}
