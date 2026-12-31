#ifndef PLANET_CONFIG_H
#define PLANET_CONFIG_H

#include <raylib.h>
#include <math.h>

typedef struct {
    float tilt; /* axial tilt in degrees from +y toward +z */
    Vector3 axis;
    float angle;
    char texture_path[64];
    Texture2D texture;
    Model model;
} celestial_body;

static celestial_body moon = {
    .tilt = 6.7f,
    .texture_path = "2k_moon.jpg",
};

static celestial_body mercury = {
    .tilt = 0.034f,
    .texture_path = "2k_mercury.jpg",
};

static celestial_body venus = {
    .tilt = 177.4f, /* retrograde spin */
    .texture_path = "2k_venus_atmosphere.jpg",
};

static celestial_body earth = {
    .tilt = 23.44f,
    .texture_path = "2k_earth_daymap.jpg",
};

static celestial_body mars = {
    .tilt = 25.19f,
    .texture_path = "2k_mars.jpg",
};

static celestial_body jupiter = {
    .tilt = 3.13f,
    .texture_path = "2k_jupiter.png",
};

static celestial_body saturn = {
    .tilt = 26.73f,
    .texture_path = "2k_saturn.png",
};

static celestial_body uranus = {
    .tilt = 97.77f,
    .texture_path = "2k_uranus.png",
};

static celestial_body neptune = {
    .tilt = 28.32f,
    .texture_path = "2k_neptune.png",
};

#endif
