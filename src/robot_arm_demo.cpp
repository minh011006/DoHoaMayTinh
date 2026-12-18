#include "robot_arm.hpp"

#include <GL/freeglut.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <string_view>

namespace {

using robot::Frame;
using robot::Joint;
using robot::ObjectState;
using robot::Vec3;

struct Color {
    GLfloat r;
    GLfloat g;
    GLfloat b;
};

constexpr int canvasWidth = 1180;
constexpr int canvasHeight = 780;
constexpr double pi = 3.14159265358979323846;
constexpr Color armColor{0.96f, 0.56f, 0.16f};
constexpr Color armAccent{1.0f, 0.76f, 0.31f};
constexpr Color steel{0.48f, 0.58f, 0.66f};
constexpr Color darkSteel{0.18f, 0.25f, 0.32f};
constexpr Color trayColor{0.17f, 0.39f, 0.49f};
constexpr Color blockColor{0.19f, 0.77f, 0.57f};
constexpr std::wstring_view closeHint = L"C: \u0110\u00f3ng k\u1eb9p / g\u1eafp";
constexpr std::wstring_view openHint = L"V: M\u1edf k\u1eb9p / th\u1ea3";
constexpr std::wstring_view heldText = L"\u0110ang gi\u1eef v\u1eadt";
constexpr std::wstring_view missText = L"Ch\u01b0a g\u1eafp \u0111\u01b0\u1ee3c";

robot::Simulation simulation;
int width = canvasWidth;
int height = canvasHeight;
double cameraYaw = -64.0;
double cameraPitch = 29.0;
bool dragging = false;
int mouseX = 0;
int mouseY = 0;
bool resetHint = false;
GLuint closeHintGlyphs = 0;
GLuint openHintGlyphs = 0;
GLuint heldTextGlyphs = 0;
GLuint missTextGlyphs = 0;
auto lastTick = std::chrono::steady_clock::now();

void material(Color color) {
    const GLfloat diffuse[] = {color.r, color.g, color.b, 1.0f};
    const GLfloat specular[] = {0.25f, 0.25f, 0.25f, 1.0f};
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE, diffuse);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, specular);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 25.0f);
}

void applyFrame(const Frame& frame) {
    const GLdouble matrix[] = {
        frame.x.x, frame.x.y, frame.x.z, 0.0,
        frame.y.x, frame.y.y, frame.y.z, 0.0,
        frame.z.x, frame.z.y, frame.z.z, 0.0,
        frame.origin.x, frame.origin.y, frame.origin.z, 1.0
    };
    glMultMatrixd(matrix);
}

void box(Vec3 center, Vec3 size, Color color) {
    glPushMatrix();
    glTranslated(center.x, center.y, center.z);
    glScaled(size.x, size.y, size.z);
    material(color);
    glutSolidCube(1.0);
    glPopMatrix();
}

void verticalCylinder(Vec3 origin, double radius, double length, Color color) {
    glPushMatrix();
    glTranslated(origin.x, origin.y, origin.z);
    glRotated(-90, 1, 0, 0);
    material(color);
    glutSolidCylinder(radius, length, 36, 1);
    glPopMatrix();
}

void joint(double radius, double widthAlongZ) {
    glPushMatrix();
    glTranslated(0.0, 0.0, -widthAlongZ / 2.0);
    material(darkSteel);
    glutSolidCylinder(radius, widthAlongZ, 32, 1);
    glTranslated(0.0, 0.0, -0.014);
    material(steel);
    glutSolidCylinder(radius * 0.69, widthAlongZ + 0.028, 28, 1);
    glPopMatrix();
}

void link(const Frame& frame, double length, double thickness, double breadth, double radius) {
    glPushMatrix();
    applyFrame(frame);
    box({length / 2.0, 0.0, 0.0}, {length - 0.13, thickness, breadth}, armColor);
    box({length / 2.0, thickness / 2.0, 0.0},
        {length - 0.38, 0.035, breadth * 0.66}, armAccent);
    joint(radius, breadth + 0.12);
    glPopMatrix();
}

void drawRobot() {
    const auto frames = robot::armFrames(simulation.pose());
    verticalCylinder({0.0, 0.0, 0.0}, 0.59, 0.11, darkSteel);
    verticalCylinder({0.0, 0.11, 0.0}, 0.50, 0.11, steel);
    glPushMatrix();
    applyFrame(frames.base);
    verticalCylinder({0.0, 0.22, 0.0}, 0.41, 0.21, armColor);
    box({0.0, 0.50, 0.0}, {0.39, 0.34, 0.43}, darkSteel);
    box({0.34, 0.33, 0.0}, {0.10, 0.07, 0.13}, armAccent);
    glPopMatrix();

    link(frames.shoulder, robot::upperLength, 0.30, 0.32, 0.23);
    link(frames.elbow, robot::forearmLength, 0.23, 0.26, 0.18);

    glPushMatrix();
    applyFrame(frames.gripper);
    joint(0.13, 0.26);
    box({0.15, 0.0, 0.0}, {0.22, 0.19, 0.77}, darkSteel);
    const double gap = robot::fingerGap(simulation.pose().opening);
    for (double side : {-1.0, 1.0}) {
        const double z = side * (gap + robot::fingerThickness) / 2.0;
        box({0.40, 0.0, z}, {0.39, 0.13, robot::fingerThickness}, steel);
        box({robot::padCenter, 0.0, z},
            {robot::padLength, robot::padHeight, robot::fingerThickness}, darkSteel);
    }
    glPopMatrix();
}

void drawBench() {
    constexpr Color worktop{0.27f, 0.32f, 0.37f};
    constexpr Color sides{0.21f, 0.26f, 0.31f};
    box({0.0, -1.14, 0.0}, {16.0, 0.12, 14.0}, {0.085f, 0.125f, 0.18f});
    box({0.0, -0.09, 0.0}, {6.45, 0.18, 5.25}, worktop);
    for (double x : {-2.94, 2.94}) {
        for (double z : {-2.32, 2.32}) {
            box({x, -0.63, z}, {0.24, 0.90, 0.24}, sides);
        }
    }

    const Vec3 pickup = robot::pickupCenter();
    const Color mark{0.39f, 0.51f, 0.57f};
    constexpr double edge = 0.25;
    for (double side : {-1.0, 1.0}) {
        box({pickup.x + side * edge, 0.004, pickup.z}, {0.023, 0.008, 0.51}, mark);
        box({pickup.x, 0.004, pickup.z + side * edge}, {0.51, 0.008, 0.023}, mark);
    }

    const Vec3 tray = robot::trayCenter();
    box({tray.x, robot::trayFloor / 2.0, tray.z}, {1.24, robot::trayFloor, 1.14}, trayColor);
    for (double side : {-1.0, 1.0}) {
        box({tray.x + side * 0.57, 0.13, tray.z}, {0.10, 0.10, 1.14}, trayColor);
        box({tray.x, 0.13, tray.z + side * 0.52}, {1.04, 0.10, 0.10}, trayColor);
    }
    box({tray.x, 0.131, tray.z + 0.574}, {0.46, 0.046, 0.014}, {0.35f, 0.70f, 0.78f});
}

void drawBlock() {
    const double size = robot::blockSize;
    glPushMatrix();
    applyFrame(simulation.object());
    box({0.0, 0.0, 0.0}, {size, size, size}, blockColor);
    box({0.0, size / 2.0, 0.0}, {0.12, 0.008, 0.29}, {0.65f, 0.97f, 0.74f});
    glPopMatrix();
}

void useSceneProjection() {
    const double aspect = static_cast<double>(width) / height;
    const double nearPlane = 0.1;
    const double top = nearPlane * std::tan(22.0 * pi / 180.0);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glFrustum(-top * aspect, top * aspect, -top, top, nearPlane, 40.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    const GLfloat ambient[] = {0.29f, 0.32f, 0.37f, 1.0f};
    const GLfloat key[] = {0.85f, 0.81f, 0.73f, 1.0f};
    const GLfloat fill[] = {0.31f, 0.39f, 0.51f, 1.0f};
    const GLfloat keyDirection[] = {-0.55f, 0.90f, 0.80f, 0.0f};
    const GLfloat fillDirection[] = {0.70f, 0.35f, -0.45f, 0.0f};
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, ambient);
    glLightfv(GL_LIGHT0, GL_POSITION, keyDirection);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, key);
    glLightfv(GL_LIGHT0, GL_SPECULAR, key);
    glLightfv(GL_LIGHT1, GL_POSITION, fillDirection);
    glLightfv(GL_LIGHT1, GL_DIFFUSE, fill);

    glTranslated(0.0, 0.0, -8.7);
    glRotated(cameraPitch, 1, 0, 0);
    glRotated(cameraYaw, 0, 1, 0);
    glTranslated(-0.32, -0.62, 0.0);
}

void label(double x, double y, const std::string& text, void* font = GLUT_BITMAP_9_BY_15) {
    glRasterPos2d(x, y);
    for (const unsigned char c : text) {
        glutBitmapCharacter(font, c);
    }
}

void initializeHudText() {
#ifdef _WIN32
    const HDC context = wglGetCurrentDC();
    if (!context) {
        return;
    }
    const HFONT font = CreateFontW(-17, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
        DEFAULT_PITCH, L"Segoe UI");
    if (!font) {
        return;
    }
    const HGDIOBJ previous = SelectObject(context, font);
    if (previous && previous != HGDI_ERROR) {
        // Use a Windows font for the Vietnamese glyphs missing from the GLUT bitmap font.
        const auto compile = [&](std::wstring_view text) {
            const auto count = static_cast<GLsizei>(text.size());
            const GLuint first = glGenLists(count);
            for (GLsizei i = 0; first && i < count; ++i) {
                if (!wglUseFontBitmapsW(context, text[i], 1, first + i)) {
                    glDeleteLists(first, count);
                    return 0u;
                }
            }
            return first;
        };
        closeHintGlyphs = compile(closeHint);
        openHintGlyphs = compile(openHint);
        heldTextGlyphs = compile(heldText);
        missTextGlyphs = compile(missText);
        SelectObject(context, previous);
    }
    DeleteObject(font);
#endif
}

void unicodeLabel(double x, double y, GLuint glyphs, std::size_t count, const char* fallback) {
    if (!glyphs) {
        label(x, y, fallback);
        return;
    }
    glRasterPos2d(x, y);
    for (std::size_t i = 0; i < count; ++i) {
        glCallList(glyphs + static_cast<GLuint>(i));
    }
}

void band(double top, double bottom) {
    glColor3f(0.06f, 0.09f, 0.14f);
    glBegin(GL_QUADS);
    glVertex2d(0, top);
    glVertex2d(canvasWidth, top);
    glVertex2d(canvasWidth, bottom);
    glVertex2d(0, bottom);
    glEnd();
}

const char* blockStatus() {
    switch (simulation.objectState()) {
    case ObjectState::AtPickup: return "BLOCK AT PICKUP";
    case ObjectState::Held: return "BLOCK HELD";
    case ObjectState::Falling: return "BLOCK RELEASED";
    case ObjectState::InTray: return "BLOCK IN TRAY";
    case ObjectState::OnTable: return "BLOCK ON TABLE";
    }
    return "";
}

void drawOverlay() {
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, canvasWidth, canvasHeight, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    band(0, 76);
    band(704, canvasHeight);

    glColor3f(0.91f, 0.94f, 0.98f);
    label(24, 30, "ROBOT ARM 3D", GLUT_BITMAP_HELVETICA_18);
    label(24, 57, resetHint ? "Press R to return the block to pickup" : simulation.phase());
    glColor3f(0.37f, 0.88f, 0.71f);
    const auto& pose = simulation.pose();
    if (simulation.objectState() == ObjectState::Held) {
        unicodeLabel(700, 30, heldTextGlyphs, heldText.size(), "Holding block");
    } else if (pose.opening == 0.0) {
        glColor3f(1.0f, 0.65f, 0.37f);
        unicodeLabel(700, 30, missTextGlyphs, missText.size(), "No block grasped");
    } else {
        label(700, 30, blockStatus());
    }
    const auto degrees = [](double angle) { return std::to_string(std::lround(angle)); };
    glColor3f(0.75f, 0.82f, 0.89f);
    label(700, 57, "Base " + degrees(pose.base) + "  Shoulder " + degrees(pose.shoulder) +
        "  Elbow " + degrees(pose.elbow) + "  Wrist " + degrees(pose.wrist));
    label(24, 731, "A/D Base    W/S Shoulder    Q/E Elbow    Z/X Wrist");
    unicodeLabel(515, 731, closeHintGlyphs, closeHint.size(), "C: Close / grab");
    unicodeLabel(675, 731, openHintGlyphs, openHint.size(), "V: Open / release");
    label(24, 756, "Drag left mouse: orbit    Space: auto cycle    R: reset    Esc: quit");
}

void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    useSceneProjection();
    drawBench();
    drawRobot();
    drawBlock();
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    drawOverlay();
    glutSwapBuffers();
}

void reshape(int w, int h) {
    width = std::max(1, w);
    height = std::max(1, h);
    glViewport(0, 0, width, height);
}

void mouse(int button, int state, int x, int y) {
    if (button == GLUT_LEFT_BUTTON) {
        dragging = state == GLUT_DOWN;
        mouseX = x;
        mouseY = y;
    }
}

void drag(int x, int y) {
    if (dragging) {
        cameraYaw = std::remainder(cameraYaw + (x - mouseX) * 0.42, 360.0);
        cameraPitch = std::clamp(cameraPitch + (y - mouseY) * 0.42, 12.0, 75.0);
        mouseX = x;
        mouseY = y;
        glutPostRedisplay();
    }
}

void keyboard(unsigned char key, int, int) {
    if (key >= 'A' && key <= 'Z') {
        key = static_cast<unsigned char>(key - 'A' + 'a');
    }
    constexpr double step = 5.0;
    switch (key) {
    case 'a': simulation.adjust(Joint::Base, -step); break;
    case 'd': simulation.adjust(Joint::Base, step); break;
    case 'w': simulation.adjust(Joint::Shoulder, step); break;
    case 's': simulation.adjust(Joint::Shoulder, -step); break;
    case 'q': simulation.adjust(Joint::Elbow, -step); break;
    case 'e': simulation.adjust(Joint::Elbow, step); break;
    case 'z': simulation.adjust(Joint::Wrist, -step); break;
    case 'x': simulation.adjust(Joint::Wrist, step); break;
    case 'c': simulation.adjust(Joint::Gripper, -1.0); break;
    case 'v': simulation.adjust(Joint::Gripper, 1.0); break;
    case ' ':
        if (!simulation.running()) {
            resetHint = !simulation.startAuto();
        }
        break;
    case 'r':
        simulation.reset();
        resetHint = false;
        break;
    case 27:
        glutLeaveMainLoop();
        return;
    default:
        return;
    }
    glutPostRedisplay();
}

void tick(int) {
    const auto now = std::chrono::steady_clock::now();
    const double seconds = std::chrono::duration<double>(now - lastTick).count();
    lastTick = now;
    if (simulation.running() || simulation.objectState() == ObjectState::Falling) {
        simulation.advance(std::min(seconds, 0.10));
        glutPostRedisplay();
    }
    glutTimerFunc(16, tick, 0);
}

}  // namespace

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(width, height);
    glutCreateWindow("Robot arm 3D - DoHoaMayTinh");
    initializeHudText();
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);
    glClearColor(0.11f, 0.16f, 0.24f, 1.0f);
    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHT1);
    glEnable(GL_NORMALIZE);
    glShadeModel(GL_SMOOTH);
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutMouseFunc(mouse);
    glutMotionFunc(drag);
    glutKeyboardFunc(keyboard);
    lastTick = std::chrono::steady_clock::now();
    glutTimerFunc(16, tick, 0);
    glutMainLoop();
}
