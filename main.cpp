#include <GL/freeglut.h>
#include <GL/glu.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace {
constexpr float PI = 3.14159265358979323846f;
constexpr int WINDOW_W = 1280;
constexpr int WINDOW_H = 800;

enum TextureId {
    TEX_SUN, TEX_MERCURY, TEX_VENUS, TEX_EARTH, TEX_MARS,
    TEX_JUPITER, TEX_SATURN, TEX_URANUS, TEX_NEPTUNE, TEX_MOON,
    TEX_SATURN_RING, TEX_COUNT
};

const std::array<std::string, TEX_COUNT> textureFiles = {
    "textures/sun.bmp",
    "textures/mercury.bmp",
    "textures/venus.bmp",
    "textures/earth.bmp",
    "textures/mars.bmp",
    "textures/jupiter.bmp",
    "textures/saturn.bmp",
    "textures/uranus.bmp",
    "textures/neptune.bmp",
    "textures/moon.bmp",
    "textures/saturn_ring.bmp"
};

std::array<GLuint, TEX_COUNT> textures{};

struct Planet {
    const char* name;
    float orbitRadius;
    float radius;
    float orbitSpeed;
    float rotationSpeed;
    float axialTilt;
    TextureId texture;
    bool hasRing;
};

const std::array<Planet, 8> planets = {{
    {"Mercury", 4.0f, 0.32f, 95.0f, 75.0f,  2.0f, TEX_MERCURY, false},
    {"Venus",   5.8f, 0.53f, 70.0f, 18.0f, 177.0f, TEX_VENUS,   false},
    {"Earth",   7.9f, 0.58f, 54.0f, 95.0f,  23.4f, TEX_EARTH,   false},
    {"Mars",    9.9f, 0.43f, 42.0f, 88.0f,  25.0f, TEX_MARS,    false},
    {"Jupiter",14.0f, 1.25f, 23.0f, 160.0f,  3.0f, TEX_JUPITER, false},
    {"Saturn", 18.1f, 1.03f, 16.0f, 130.0f,  27.0f, TEX_SATURN,  true},
    {"Uranus", 22.3f, 0.78f, 11.0f, 68.0f,  97.8f, TEX_URANUS,  false},
    {"Neptune",26.0f, 0.75f,  8.0f, 72.0f,  28.0f, TEX_NEPTUNE, false}
}};

struct Asteroid {
    float angle;
    float orbit;
    float y;
    float size;
    float spin;
};
std::vector<Asteroid> asteroidBelt;

float cameraYaw = 34.0f;
float cameraPitch = 24.0f;
float cameraDistance = 49.0f;
bool perspectiveProjection = true;
int windowWidth = WINDOW_W;
int windowHeight = WINDOW_H;

bool dragging = false;
int lastMouseX = 0;
int lastMouseY = 0;

bool paused = false;
float simulationTime = 0.0f;
float timeScale = 1.0f;
int previousTick = 0;

float radians(float degrees) { return degrees * PI / 180.0f; }

std::uint32_t readU32(const unsigned char* p) {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) |
           (static_cast<std::uint32_t>(p[3]) << 24);
}

bool loadBMPTexture(const std::string& path, GLuint& textureId) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        std::cerr << "[texture] Cannot open: " << path << '\n';
        return false;
    }

    unsigned char header[54]{};
    file.read(reinterpret_cast<char*>(header), sizeof(header));
    if (file.gcount() != static_cast<std::streamsize>(sizeof(header)) ||
        header[0] != 'B' || header[1] != 'M') {
        std::cerr << "[texture] Invalid BMP file: " << path << '\n';
        return false;
    }

    const std::uint32_t dataOffset = readU32(header + 10);
    const int width = static_cast<int>(readU32(header + 18));
    const int signedHeight = static_cast<int>(readU32(header + 22));
    const std::uint16_t bitsPerPixel = static_cast<std::uint16_t>(header[28] | (header[29] << 8));
    const std::uint32_t compression = readU32(header + 30);

    if (width <= 0 || signedHeight == 0 || bitsPerPixel != 24 || compression != 0) {
        std::cerr << "[texture] Only uncompressed 24-bit BMP is supported: " << path << '\n';
        return false;
    }

    const int height = std::abs(signedHeight);
    const bool topDown = signedHeight < 0;
    const std::size_t rowStride = (static_cast<std::size_t>(width) * 3u + 3u) & ~std::size_t(3u);
    std::vector<unsigned char> row(rowStride);
    std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * height * 3u);

    file.seekg(static_cast<std::streamoff>(dataOffset), std::ios::beg);
    for (int fileY = 0; fileY < height; ++fileY) {
        file.read(reinterpret_cast<char*>(row.data()), static_cast<std::streamsize>(rowStride));
        if (!file) {
            std::cerr << "[texture] Truncated BMP file: " << path << '\n';
            return false;
        }
        const int targetY = topDown ? (height - 1 - fileY) : fileY;
        for (int x = 0; x < width; ++x) {
            const std::size_t src = static_cast<std::size_t>(x) * 3u;
            const std::size_t dst = (static_cast<std::size_t>(targetY) * width + x) * 3u;
            pixels[dst + 0] = row[src + 2]; // BGR -> RGB
            pixels[dst + 1] = row[src + 1];
            pixels[dst + 2] = row[src + 0];
        }
    }

    glGenTextures(1, &textureId);
    glBindTexture(GL_TEXTURE_2D, textureId);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGB, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    return true;
}

void loadAllTextures() {
    for (std::size_t i = 0; i < textureFiles.size(); ++i) {
        if (!loadBMPTexture(textureFiles[i], textures[i])) {
            std::cerr << "[warning] Object will use the default texture for " << textureFiles[i] << '\n';
        }
    }
}

void setMaterial(float r, float g, float b, float shininess = 24.0f) {
    const GLfloat diffuse[] = {r, g, b, 1.0f};
    const GLfloat specular[] = {0.35f, 0.35f, 0.35f, 1.0f};
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, diffuse);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, specular);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, shininess);
}

void drawTexturedSphere(float radius, int slices = 48, int stacks = 28) {
    for (int i = 0; i < stacks; ++i) {
        const float lat0 = -PI * 0.5f + PI * static_cast<float>(i) / stacks;
        const float lat1 = -PI * 0.5f + PI * static_cast<float>(i + 1) / stacks;
        glBegin(GL_TRIANGLE_STRIP);
        for (int j = 0; j <= slices; ++j) {
            const float u = static_cast<float>(j) / slices;
            const float longitude = 2.0f * PI * u;
            const float c = std::cos(longitude);
            const float s = std::sin(longitude);

            const std::array<float, 2> latitudes = {lat1, lat0};
            for (float latitude : latitudes) {
                const float x = std::cos(latitude) * c;
                const float y = std::sin(latitude);
                const float z = std::cos(latitude) * s;
                const float v = (latitude + PI * 0.5f) / PI;
                glNormal3f(x, y, z);
                glTexCoord2f(u, v);
                glVertex3f(radius * x, radius * y, radius * z);
            }
        }
        glEnd();
    }
}

void drawOrbit(float radius) {
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glColor4f(0.30f, 0.43f, 0.58f, 0.36f);
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < 180; ++i) {
        const float a = 2.0f * PI * static_cast<float>(i) / 180.0f;
        glVertex3f(radius * std::cos(a), 0.0f, radius * std::sin(a));
    }
    glEnd();
    glEnable(GL_LIGHTING);
}

void drawPlatform() {
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glColor3f(0.018f, 0.028f, 0.055f);
    glBegin(GL_QUADS);
    glVertex3f(-39.0f, -2.65f, -39.0f);
    glVertex3f(-39.0f, -2.65f,  39.0f);
    glVertex3f( 39.0f, -2.65f,  39.0f);
    glVertex3f( 39.0f, -2.65f, -39.0f);
    glEnd();

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.13f, 0.22f, 0.34f, 0.23f);
    glBegin(GL_LINES);
    for (int i = -36; i <= 36; i += 3) {
        glVertex3f(static_cast<float>(i), -2.64f, -36.0f);
        glVertex3f(static_cast<float>(i), -2.64f,  36.0f);
        glVertex3f(-36.0f, -2.64f, static_cast<float>(i));
        glVertex3f( 36.0f, -2.64f, static_cast<float>(i));
    }
    glEnd();
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

void drawPlanarShadow(float x, float z, float radius) {
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.0f, 0.0f, 0.0f, 0.42f);
    glBegin(GL_TRIANGLE_FAN);
    glVertex3f(x, -2.625f, z);
    for (int i = 0; i <= 48; ++i) {
        const float a = 2.0f * PI * static_cast<float>(i) / 48.0f;
        glVertex3f(x + std::cos(a) * radius * 1.7f,
                   -2.625f,
                   z + std::sin(a) * radius * 1.15f);
    }
    glEnd();
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

void drawSaturnRings() {
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, textures[TEX_SATURN_RING]);
    setMaterial(0.92f, 0.82f, 0.64f, 12.0f);
    glNormal3f(0.0f, 1.0f, 0.0f);
    const float inner = 1.32f;
    const float outer = 2.12f;
    glBegin(GL_TRIANGLE_STRIP);
    for (int i = 0; i <= 180; ++i) {
        const float a = 2.0f * PI * static_cast<float>(i) / 180.0f;
        const float x = std::cos(a);
        const float z = std::sin(a);
        const float u = static_cast<float>(i) / 180.0f;
        glTexCoord2f(u, 0.0f); glVertex3f(inner * x, 0.0f, inner * z);
        glTexCoord2f(u, 1.0f); glVertex3f(outer * x, 0.0f, outer * z);
    }
    glEnd();
    glBindTexture(GL_TEXTURE_2D, 0);
}

void drawMoon(float orbitAngle) {
    glPushMatrix();
    glRotatef(orbitAngle, 0.0f, 1.0f, 0.0f);
    glTranslatef(1.25f, 0.0f, 0.0f);
    glRotatef(simulationTime * 45.0f, 0.0f, 1.0f, 0.0f);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, textures[TEX_MOON]);
    setMaterial(1.0f, 1.0f, 1.0f, 10.0f);
    drawTexturedSphere(0.19f, 28, 16);
    glBindTexture(GL_TEXTURE_2D, 0);
    glPopMatrix();
}

void drawSatelliteModel() {
    glDisable(GL_TEXTURE_2D);
    setMaterial(0.72f, 0.76f, 0.82f, 36.0f);
    glPushMatrix();
    glScalef(0.34f, 0.27f, 0.30f);
    glutSolidCube(1.0);
    glPopMatrix();

    setMaterial(0.12f, 0.35f, 0.68f, 18.0f);
    glPushMatrix();
    glTranslatef(-0.48f, 0.0f, 0.0f);
    glScalef(0.52f, 0.035f, 0.34f);
    glutSolidCube(1.0);
    glPopMatrix();
    glPushMatrix();
    glTranslatef(0.48f, 0.0f, 0.0f);
    glScalef(0.52f, 0.035f, 0.34f);
    glutSolidCube(1.0);
    glPopMatrix();
}

void drawEarthSatellite(float orbitAngle) {
    glPushMatrix();
    glRotatef(orbitAngle, 0.0f, 1.0f, 0.0f);
    glTranslatef(0.0f, 0.82f, 0.0f);
    glRotatef(simulationTime * 110.0f, 0.0f, 1.0f, 0.0f);
    drawSatelliteModel();
    glPopMatrix();
}

void drawPlanet(const Planet& planet, std::size_t index) {
    const float orbitAngle = simulationTime * planet.orbitSpeed;
    const float a = radians(orbitAngle);
    const float worldX = planet.orbitRadius * std::cos(a);
    const float worldZ = -planet.orbitRadius * std::sin(a);
    drawPlanarShadow(worldX, worldZ, planet.radius);

    drawOrbit(planet.orbitRadius);

    glPushMatrix();
    glRotatef(orbitAngle, 0.0f, 1.0f, 0.0f);
    glTranslatef(planet.orbitRadius, 0.0f, 0.0f);
    glRotatef(planet.axialTilt, 0.0f, 0.0f, 1.0f);
    glRotatef(simulationTime * planet.rotationSpeed, 0.0f, 1.0f, 0.0f);

    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, textures[planet.texture]);
    setMaterial(1.0f, 1.0f, 1.0f, 28.0f);
    drawTexturedSphere(planet.radius);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);

    if (planet.hasRing) {
        glPushMatrix();
        glRotatef(18.0f, 1.0f, 0.0f, 0.0f);
        drawSaturnRings();
        glPopMatrix();
    }

    if (index == 2) { 
        drawMoon(simulationTime * 82.0f);
        drawEarthSatellite(simulationTime * 125.0f);
    }
    glPopMatrix();
}

void drawSun() {
    glPushMatrix();
    glRotatef(simulationTime * 8.0f, 0.0f, 1.0f, 0.0f);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, textures[TEX_SUN]);
    glDisable(GL_LIGHTING); 
    glColor3f(1.0f, 0.94f, 0.78f);
    drawTexturedSphere(1.85f, 64, 40);
    glEnable(GL_LIGHTING);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
    glPopMatrix();

    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    for (int ring = 0; ring < 3; ++ring) {
        const float radius = 2.05f + ring * 0.22f;
        glColor4f(1.0f, 0.47f, 0.12f, 0.15f - ring * 0.035f);
        glBegin(GL_LINE_LOOP);
        for (int i = 0; i < 120; ++i) {
            const float a = 2.0f * PI * static_cast<float>(i) / 120.0f;
            glVertex3f(std::cos(a) * radius, 0.0f, std::sin(a) * radius);
        }
        glEnd();
    }
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

void drawAsteroidBelt() {
    glDisable(GL_TEXTURE_2D);
    setMaterial(0.57f, 0.50f, 0.42f, 8.0f);
    for (const Asteroid& asteroid : asteroidBelt) {
        glPushMatrix();
        glRotatef(asteroid.angle + simulationTime * asteroid.spin, 0.0f, 1.0f, 0.0f);
        glTranslatef(asteroid.orbit, asteroid.y, 0.0f);
        glRotatef(simulationTime * asteroid.spin * 2.3f, 1.0f, 0.4f, 0.7f);
        glScalef(asteroid.size, asteroid.size * 0.72f, asteroid.size * 0.88f);
        glutSolidCube(1.0);
        glPopMatrix();
    }
}

void createAsteroidBelt() {
    asteroidBelt.clear();
    std::uint32_t state = 0x2A73B19Du;
    auto next01 = [&state]() {
        state = state * 1664525u + 1013904223u;
        return static_cast<float>((state >> 8) & 0x00FFFFFFu) / 16777215.0f;
    };
    for (int i = 0; i < 260; ++i) {
        Asteroid rock{};
        rock.angle = next01() * 360.0f;
        rock.orbit = 11.4f + next01() * 1.35f;
        rock.y = (next01() - 0.5f) * 0.55f;
        rock.size = 0.045f + next01() * 0.10f;
        rock.spin = 5.0f + next01() * 17.0f;
        asteroidBelt.push_back(rock);
    }
}

void createStars() {
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glPointSize(1.5f);
    glBegin(GL_POINTS);
    std::uint32_t state = 0x91E10DA5u;
    auto next01 = [&state]() {
        state = state * 1103515245u + 12345u;
        return static_cast<float>((state >> 8) & 0x00FFFFFFu) / 16777215.0f;
    };
    for (int i = 0; i < 650; ++i) {
        const float x = (next01() - 0.5f) * 150.0f;
        const float y = (next01() - 0.5f) * 100.0f;
        const float z = (next01() - 0.5f) * 150.0f;
        const float brightness = 0.35f + next01() * 0.65f;
        glColor3f(brightness * 0.78f, brightness * 0.86f, brightness);
        glVertex3f(x, y, z);
    }
    glEnd();
    glEnable(GL_LIGHTING);
}

void configureLights() {
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHT1);
    glEnable(GL_LIGHT2);
    glEnable(GL_NORMALIZE);
    glShadeModel(GL_SMOOTH);

    const GLfloat ambientScene[] = {0.055f, 0.065f, 0.10f, 1.0f};
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, ambientScene);

    const GLfloat l0Ambient[]  = {0.12f, 0.075f, 0.035f, 1.0f};
    const GLfloat l0Diffuse[]  = {1.0f, 0.82f, 0.61f, 1.0f};
    const GLfloat l0Specular[] = {1.0f, 0.92f, 0.78f, 1.0f};
    glLightfv(GL_LIGHT0, GL_AMBIENT, l0Ambient);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, l0Diffuse);
    glLightfv(GL_LIGHT0, GL_SPECULAR, l0Specular);
    glLightf(GL_LIGHT0, GL_CONSTANT_ATTENUATION, 1.0f);
    glLightf(GL_LIGHT0, GL_LINEAR_ATTENUATION, 0.008f);
    glLightf(GL_LIGHT0, GL_QUADRATIC_ATTENUATION, 0.0005f);

    const GLfloat l1Ambient[]  = {0.015f, 0.025f, 0.07f, 1.0f};
    const GLfloat l1Diffuse[]  = {0.22f, 0.42f, 0.95f, 1.0f};
    const GLfloat l1Specular[] = {0.30f, 0.48f, 1.0f, 1.0f};
    glLightfv(GL_LIGHT1, GL_AMBIENT, l1Ambient);
    glLightfv(GL_LIGHT1, GL_DIFFUSE, l1Diffuse);
    glLightfv(GL_LIGHT1, GL_SPECULAR, l1Specular);
    glLightf(GL_LIGHT1, GL_CONSTANT_ATTENUATION, 1.0f);
    glLightf(GL_LIGHT1, GL_LINEAR_ATTENUATION, 0.018f);

    const GLfloat l2Ambient[]  = {0.05f, 0.015f, 0.025f, 1.0f};
    const GLfloat l2Diffuse[]  = {0.82f, 0.25f, 0.18f, 1.0f};
    const GLfloat l2Specular[] = {0.95f, 0.36f, 0.24f, 1.0f};
    glLightfv(GL_LIGHT2, GL_AMBIENT, l2Ambient);
    glLightfv(GL_LIGHT2, GL_DIFFUSE, l2Diffuse);
    glLightfv(GL_LIGHT2, GL_SPECULAR, l2Specular);
    glLightf(GL_LIGHT2, GL_CONSTANT_ATTENUATION, 1.0f);
    glLightf(GL_LIGHT2, GL_LINEAR_ATTENUATION, 0.020f);
}

void setCamera() {
    const float yaw = radians(cameraYaw);
    const float pitch = radians(cameraPitch);
    const float horizontal = cameraDistance * std::cos(pitch);
    const float eyeX = horizontal * std::sin(yaw);
    const float eyeY = cameraDistance * std::sin(pitch);
    const float eyeZ = horizontal * std::cos(yaw);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(eyeX, eyeY, eyeZ,
              0.0, 0.0, 0.0,
              0.0, 1.0, 0.0);

    const GLfloat light0Position[] = {0.0f, 0.7f, 0.0f, 1.0f};
    const GLfloat light1Position[] = {-16.0f, 11.0f, 14.0f, 1.0f};
    const GLfloat light2Position[] = {22.0f, 8.0f, -18.0f, 1.0f};
    glLightfv(GL_LIGHT0, GL_POSITION, light0Position);
    glLightfv(GL_LIGHT1, GL_POSITION, light1Position);
    glLightfv(GL_LIGHT2, GL_POSITION, light2Position);
}

void updateProjection() {
    const float aspect = (windowHeight > 0)
        ? static_cast<float>(windowWidth) / static_cast<float>(windowHeight)
        : 1.0f;
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    if (perspectiveProjection) {
        gluPerspective(48.0, aspect, 0.1, 260.0);
    } else {
        const float halfHeight = cameraDistance * 0.58f;
        const float halfWidth = halfHeight * aspect;
        glOrtho(-halfWidth, halfWidth, -halfHeight, halfHeight, -260.0, 260.0);
    }
    glMatrixMode(GL_MODELVIEW);
}

void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    updateProjection();
    setCamera();

    createStars();
    drawPlatform();

    drawSun();
    for (std::size_t i = 0; i < planets.size(); ++i) {
        drawPlanet(planets[i], i);
    }
    drawAsteroidBelt();

    glutSwapBuffers();
}

void reshape(int width, int height) {
    windowWidth = std::max(width, 1);
    windowHeight = std::max(height, 1);
    glViewport(0, 0, windowWidth, windowHeight);
    updateProjection();
}

void keyboard(unsigned char key, int, int) {
    switch (key) {
        case 27: std::exit(0); break; // Esc
        case 'p': case 'P': perspectiveProjection = true; updateProjection(); break;
        case 'o': case 'O': perspectiveProjection = false; updateProjection(); break;
        case ' ': paused = !paused; break;
        case '+': case '=': timeScale = std::min(timeScale * 1.25f, 5.0f); break;
        case '-': case '_': timeScale = std::max(timeScale / 1.25f, 0.1f); break;
        case 'r': case 'R':
            cameraYaw = 34.0f;
            cameraPitch = 24.0f;
            cameraDistance = 49.0f;
            simulationTime = 0.0f;
            timeScale = 1.0f;
            paused = false;
            break;
        case 'w': case 'W': cameraPitch = std::min(cameraPitch + 3.0f, 85.0f); break;
        case 's': case 'S': cameraPitch = std::max(cameraPitch - 3.0f, -85.0f); break;
        case 'a': case 'A': cameraYaw -= 3.0f; break;
        case 'd': case 'D': cameraYaw += 3.0f; break;
        default: break;
    }
    glutPostRedisplay();
}

void specialKeys(int key, int, int) {
    switch (key) {
        case GLUT_KEY_LEFT:  cameraYaw -= 3.0f; break;
        case GLUT_KEY_RIGHT: cameraYaw += 3.0f; break;
        case GLUT_KEY_UP:    cameraPitch = std::min(cameraPitch + 3.0f, 85.0f); break;
        case GLUT_KEY_DOWN:  cameraPitch = std::max(cameraPitch - 3.0f, -85.0f); break;
        default: break;
    }
    glutPostRedisplay();
}

void mouseButton(int button, int state, int x, int y) {
    if (button == GLUT_LEFT_BUTTON) {
        dragging = (state == GLUT_DOWN);
        lastMouseX = x;
        lastMouseY = y;
    }
}

void mouseMotion(int x, int y) {
    if (!dragging) return;
    const int dx = x - lastMouseX;
    const int dy = y - lastMouseY;
    cameraYaw += dx * 0.42f;
    cameraPitch = std::clamp(cameraPitch - dy * 0.34f, -85.0f, 85.0f);
    lastMouseX = x;
    lastMouseY = y;
    glutPostRedisplay();
}

void mouseWheel(int, int direction, int, int) {
    cameraDistance = std::clamp(cameraDistance - direction * 2.4f, 12.0f, 100.0f);
    glutPostRedisplay();
}

void idle() {
    const int now = glutGet(GLUT_ELAPSED_TIME);
    if (previousTick == 0) previousTick = now;
    const int delta = now - previousTick;
    previousTick = now;
    if (!paused) {
        simulationTime += static_cast<float>(delta) * 0.001f * timeScale;
    }
    glutPostRedisplay();
}

void printControls() {
    std::cout << "\n=== SOLAR SYSTEM / OpenGL ===\n"
              << "Mouse drag : orbit camera\n"
              << "Mouse wheel: zoom\n"
              << "WASD / arrows: rotate camera\n"
              << "P: perspective projection\n"
              << "O: orthographic projection\n"
              << "Space: pause / resume\n"
              << "+ / -: animation speed\n"
              << "R: reset scene and camera\n"
              << "Esc: exit\n\n";
}

void initialize() {
    glClearColor(0.006f, 0.009f, 0.025f, 1.0f);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_NORMALIZE);
    glDisable(GL_CULL_FACE);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glHint(GL_PERSPECTIVE_CORRECTION_HINT, GL_NICEST);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

    configureLights();
    loadAllTextures();
    createAsteroidBelt();
    updateProjection();
}
} 

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH | GLUT_STENCIL);
    glutInitWindowSize(WINDOW_W, WINDOW_H);
    glutInitWindowPosition(60, 40);
    glutCreateWindow("Solar System - 3D OpenGL Model");

    initialize();
    printControls();

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(specialKeys);
    glutMouseFunc(mouseButton);
    glutMotionFunc(mouseMotion);
    glutMouseWheelFunc(mouseWheel);
    glutIdleFunc(idle);

    previousTick = glutGet(GLUT_ELAPSED_TIME);
    glutMainLoop();
    return 0;
}
