
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER

#include "raylib.h"
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <cmath>
#include <algorithm>

struct Building {
    Vector3 pos;
    Vector3 size;
    Color color;
};

struct Car {
    Vector3 pos;
    float rotation;
    Color color;
    bool occupied = false;
};

struct NPC {
    Vector3 pos;
    float direction;
    float speed;
    Color color;
};

static float clampf(float value, float min, float max) {
    return std::max(min, std::min(max, value));
}

static float distanceXZ(Vector3 a, Vector3 b) {
    float x = a.x - b.x;
    float z = a.z - b.z;
    return sqrtf(x * x + z * z);
}

class MonteCity {
public:
    std::vector<Building> buildings;
    std::vector<Car> cars;
    std::vector<NPC> npcs;

    Vector3 player = {0, 1, 18};
    Vector3 velocity = {0, 0, 0};

    float playerYaw = 0;
    float cameraYaw = 0;
    float cameraPitch = 15;

    int currentCar = -1;
    bool night = false;
    bool mouseLocked = false;
    bool showMap = true;

    Camera3D camera = {};

    void generateCity() {
        Color buildingColors[] = {
            {115, 125, 145, 255},
            {145, 135, 125, 255},
            {100, 115, 130, 255},
            {165, 155, 140, 255},
            {105, 105, 120, 255},
            {130, 145, 155, 255}
        };

        // Buildings
        for (int x = -3; x <= 3; x++) {
            for (int z = -3; z <= 3; z++) {
                if (x == 0 || z == 0) continue;

                float bx = x * 65.0f;
                float bz = z * 65.0f;

                float width = 17 + (abs(x * 13 + z * 7) % 8);
                float depth = 17 + (abs(z * 11 + x * 5) % 8);
                float height = 12 + (abs(x * 19 + z * 23) % 42);

                Building b;
                b.pos = {bx, height / 2, bz};
                b.size = {width, height, depth};
                b.color = buildingColors[abs(x * 7 + z * 3) % 6];

                buildings.push_back(b);
            }
        }

        // Cars
        cars.push_back({{8, 0.8f, 15}, 0, RED});
        cars.push_back({{-8, 0.8f, -15}, 180, BLUE});
        cars.push_back({{15, 0.8f, 8}, 90, GREEN});
        cars.push_back({{-15, 0.8f, -8}, 270, ORANGE});
        cars.push_back({{75, 0.8f, 20}, 0, PURPLE});
        cars.push_back({{-75, 0.8f, -20}, 180, YELLOW});

        // Pedestrians
        for (int i = 0; i < 12; i++) {
            NPC npc;
            npc.pos = {
                (float)((i % 4) * 5 - 10),
                0.9f,
                (float)((i / 4) * 12 - 15)
            };
            npc.direction = (float)(i * 35);
            npc.speed = 1.0f + (i % 3) * 0.4f;
            npc.color = (i % 2 == 0) ? SKYBLUE : PINK;
            npcs.push_back(npc);
        }
    }

    void setupCamera() {
        camera.position = {0, 5, 10};
        camera.target = player;
        camera.up = {0, 1, 0};
        camera.fovy = 65;
        camera.projection = CAMERA_PERSPECTIVE;
    }

    bool loadScript(const char* path) {
        std::ifstream file(path);
        if (!file.is_open()) {
            TraceLog(LOG_WARNING, "MONTE: game.mtx not found, using default city.");
            return true;
        }

        std::string line;
        bool has3D = false;

        while (std::getline(file, line)) {
            if (line.find("добавить 3D") != std::string::npos) {
                has3D = true;
            }

            if (line.find("игра создать") != std::string::npos) {
                SetWindowTitle("MONTE CITY");
            }
        }

        return has3D;
    }

    void updatePlayer(float dt) {
        if (currentCar >= 0) {
            updateCar(dt);
            return;
        }

        Vector2 mouse = GetMouseDelta();

        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            DisableCursor();
            mouseLocked = true;
        }

        if (IsKeyPressed(KEY_ESCAPE)) {
            EnableCursor();
            mouseLocked = false;
        }

        if (mouseLocked) {
            cameraYaw -= mouse.x * 0.12f;
            cameraPitch += mouse.y * 0.10f;
            cameraPitch = clampf(cameraPitch, -5, 55);
        }

        float forward = 0;
        float side = 0;

        if (IsKeyDown(KEY_W)) forward += 1;
        if (IsKeyDown(KEY_S)) forward -= 1;
        if (IsKeyDown(KEY_D)) side += 1;
        if (IsKeyDown(KEY_A)) side -= 1;

        float speed = IsKeyDown(KEY_LEFT_SHIFT) ? 11.0f : 6.0f;

        float yaw = cameraYaw * DEG2RAD;

        Vector3 movement = {
            sinf(yaw) * forward + cosf(yaw) * side,
            0,
            cosf(yaw) * forward - sinf(yaw) * side
        };

        float length = sqrtf(
            movement.x * movement.x +
            movement.z * movement.z
        );

        if (length > 0.01f) {
            movement.x /= length;
            movement.z /= length;

            player.x += movement.x * speed * dt;
            player.z += movement.z * speed * dt;

            playerYaw = atan2f(movement.x, movement.z) * RAD2DEG;
        }

        // Simple jump
        if (IsKeyPressed(KEY_SPACE) && player.y <= 1.01f) {
            velocity.y = 7.5f;
        }

        velocity.y -= 18.0f * dt;
        player.y += velocity.y * dt;

        if (player.y < 1.0f) {
            player.y = 1.0f;
            velocity.y = 0;
        }

        // Enter car
        if (IsKeyPressed(KEY_E)) {
            for (int i = 0; i < (int)cars.size(); i++) {
                if (distanceXZ(player, cars[i].pos) < 4.0f) {
                    currentCar = i;
                    cars[i].occupied = true;
                    break;
                }
            }
        }

        // Camera follows player
        float distance = 7.0f;
        float pitch = cameraPitch * DEG2RAD;
        float angle = cameraYaw * DEG2RAD;

        camera.target = {
            player.x,
            player.y + 1.0f,
            player.z
        };

        camera.position = {
            player.x - sinf(angle) * cosf(pitch) * distance,
            player.y + 2.0f + sinf(pitch) * distance,
            player.z - cosf(angle) * cosf(pitch) * distance
        };
    }

    void updateCar(float dt) {
        Car& car = cars[currentCar];

        if (IsKeyPressed(KEY_E)) {
            car.occupied = false;
            player = {
                car.pos.x + 3,
                1,
                car.pos.z
            };
            currentCar = -1;
            return;
        }

        float acceleration = 0;

        if (IsKeyDown(KEY_W)) acceleration += 24;
        if (IsKeyDown(KEY_S)) acceleration -= 16;

        static float carSpeed = 0;

        carSpeed += acceleration * dt;
        carSpeed *= 0.985f;
        carSpeed = clampf(carSpeed, -12, 32);

        float steering = 0;

        if (IsKeyDown(KEY_A)) steering -= 1;
        if (IsKeyDown(KEY_D)) steering += 1;

        if (fabsf(carSpeed) > 0.5f) {
            car.rotation += steering * 100.0f * dt *
                (carSpeed > 0 ? 1 : -1);
        }

        float angle = car.rotation * DEG2RAD;

        car.pos.x += sinf(angle) * carSpeed * dt;
        car.pos.z += cosf(angle) * carSpeed * dt;

        player = {
            car.pos.x,
            1,
            car.pos.z
        };

        cameraYaw = car.rotation;

        camera.target = {
            car.pos.x,
            car.pos.y + 1,
            car.pos.z
        };

        camera.position = {
            car.pos.x - sinf(angle) * 10,
            car.pos.y + 6,
            car.pos.z - cosf(angle) * 10
        };
    }

    void drawRoads() {
        Color road = {48, 50, 55, 255};
        Color sidewalk = {125, 125, 125, 255};

        // Main roads
        DrawCube({0, -0.15f, 0}, 18, 0.2f, 500, road);
        DrawCube({0, -0.15f, 0}, 500, 0.2f, 18, road);

        // Parallel city roads
        for (int i = -3; i <= 3; i++) {
            if (i == 0) continue;

            float p = i * 65.0f;

            DrawCube({p, -0.15f, 0}, 14, 0.2f, 500, road);
            DrawCube({0, -0.15f, p}, 500, 0.2f, 14, road);

            DrawCube({p - 9, 0, 0}, 3, 0.25f, 500, sidewalk);
            DrawCube({p + 9, 0, 0}, 3, 0.25f, 500, sidewalk);

            DrawCube({0, 0, p - 9}, 500, 0.25f, 3, sidewalk);
            DrawCube({0, 0, p + 9}, 500, 0.25f, 3, sidewalk);
        }

        // Road markings
        for (int i = -12; i <= 12; i++) {
            DrawCube({i * 18.0f, -0.035f, 0}, 5, 0.02f, 0.25f, WHITE);
            DrawCube({0, -0.035f, i * 18.0f}, 0.25f, 0.02f, 5, WHITE);
        }
    }

    void drawBuildings() {
        for (const Building& b : buildings) {
            DrawCube(b.pos, b.size.x, b.size.y, b.size.z, b.color);

            DrawCubeWires(
                b.pos,
                b.size.x,
                b.size.y,
                b.size.z,
                DARKGRAY
            );

            // Windows
            for (float y = 3; y < b.size.y - 1; y += 4) {
                for (float x = -b.size.x / 2 + 2;
                     x < b.size.x / 2 - 1; x += 4) {

                    Color windowColor = night
                        ? Color{255, 220, 120, 255}
                        : Color{100, 190, 220, 255};

                    DrawCube({
                        b.pos.x + x,
                        y,
                        b.pos.z + b.size.z / 2 + 0.03f
                    }, 1.5f, 2.0f, 0.08f, windowColor);
                }
            }

            // Roof
            DrawCube({
                b.pos.x,
                b.pos.y + b.size.y / 2 + 0.15f,
                b.pos.z
            }, b.size.x + 0.5f, 0.3f, b.size.z + 0.5f, DARKGRAY);
        }
    }

    void drawCars() {
        for (const Car& car : cars) {
            DrawModelEx(
                LoadModelFromMesh(GenMeshCube(1, 1, 1)),
                car.pos,
                {0, 1, 0},
                car.rotation,
                {2.2f, 1.0f, 4.0f},
                car.color
            );

            DrawCube({
                car.pos.x,
                car.pos.y + 0.65f,
                car.pos.z
            }, 1.7f, 0.65f, 2.0f, SKYBLUE);

            // Wheels
            float angle = car.rotation * DEG2RAD;
            float sx = cosf(angle) * 1.0f;
            float sz = -sinf(angle) * 1.0f;

            for (int side : {-1, 1}) {
                DrawCube({
                    car.pos.x + sx * side,
                    0.35f,
                    car.pos.z + sz * side
                }, 0.35f, 0.55f, 0.8f, BLACK);
            }
        }
    }

    void drawNPCs() {
        for (const NPC& npc : npcs) {
            DrawCylinder(
                {npc.pos.x, npc.pos.y, npc.pos.z},
                0.35f, 0.35f, 1.4f, 8, npc.color
            );

            DrawSphere({
                npc.pos.x,
                npc.pos.y + 0.95f,
                npc.pos.z
            }, 0.3f, BEIGE);
        }
    }

    void drawPlayer() {
        if (currentCar >= 0) return;

        DrawCylinder(
            {player.x, player.y, player.z},
            0.35f, 0.35f, 1.2f, 8, BLUE
        );

        DrawSphere({
            player.x,
            player.y + 0.85f,
            player.z
        }, 0.3f, BEIGE);
    }

    void drawStreetLights() {
        for (int i = -3; i <= 3; i++) {
            float p = i * 65.0f;

            for (int j = -3; j <= 3; j++) {
                float q = j * 65.0f;

                if (i == 0 || j == 0) {
                    DrawCylinder({p + 11, 3, q + 11},
                        0.12f, 0.12f, 6, 8, DARKGRAY);

                    DrawSphere({p + 11, 6.2f, q + 11},
                        0.35f, night ? YELLOW : LIGHTGRAY);
                }
            }
        }
    }

    void drawMinimap() {
        if (!showMap) return;

        int size = 180;
        int x = GetScreenWidth() - size - 20;
        int y = 20;

        DrawRectangle(x, y, size, size, Fade(BLACK, 0.75f));
        DrawRectangleLines(x, y, size, size, WHITE);

        float scale = 0.8f;

        // Roads
        DrawRectangle(x + size / 2 - 5, y, 10, size, DARKGRAY);
        DrawRectangle(x, y + size / 2 - 5, size, 10, DARKGRAY);

        // Player
        int px = x + size / 2 + (int)(player.x * scale);
        int py = y + size / 2 + (int)(player.z * scale);

        DrawCircle(px, py, 5, GREEN);

        // Cars
        for (const Car& car : cars) {
            int cx = x + size / 2 + (int)(car.pos.x * scale);
            int cy = y + size / 2 + (int)(car.pos.z * scale);

            DrawCircle(cx, cy, 3, RED);
        }

        DrawText("MAP", x + 7, y + 7, 12, WHITE);
    }

    void drawHUD() {
        DrawRectangle(15, 15, 245, 105, Fade(BLACK, 0.65f));

        DrawText("MONTE CITY", 28, 25, 23, SKYBLUE);
        DrawText(
            currentCar >= 0 ? "MODE: DRIVING" : "MODE: WALKING",
            28, 57, 15, WHITE
        );

        DrawText(
            night ? "TIME: NIGHT" : "TIME: DAY",
            28, 82, 15, YELLOW
        );

        DrawText("WASD - MOVE | E - CAR | N - TIME",
            15, GetScreenHeight() - 28, 15, WHITE);

        if (currentCar >= 0) {
            DrawText("W/S - DRIVE | A/D - TURN | E - EXIT",
                15, GetScreenHeight() - 50, 16, YELLOW);
        }
        else {
            DrawText("SPACE - JUMP | SHIFT - RUN",
                15, GetScreenHeight() - 50, 16, YELLOW);
        }

        drawMinimap();
    }

    void run() {
        InitWindow(1280, 720, "MONTE CITY");
        SetTargetFPS(60);
        SetExitKey(KEY_NULL);

        generateCity();
        setupCamera();

        while (!WindowShouldClose()) {
            float dt = GetFrameTime();

            if (IsKeyPressed(KEY_N)) night = !night;
            if (IsKeyPressed(KEY_M)) showMap = !showMap;

            updatePlayer(dt);

            Color sky = night
                ? Color{12, 17, 35, 255}
                : Color{115, 180, 230, 255};

            BeginDrawing();
            ClearBackground(sky);

            BeginMode3D(camera);

            DrawPlane({0, -0.3f, 0}, {600, 600}, night
                ? Color{35, 45, 40, 255}
                : Color{75, 125, 70, 255});

            drawRoads();
            drawBuildings();
            drawStreetLights();
            drawCars();
            drawNPCs();
            drawPlayer();

            EndMode3D();

            drawHUD();

            EndDrawing();
        }

        if (mouseLocked) EnableCursor();

        CloseWindow();
    }
};

int main(int argc, char** argv) {
    MonteCity game;

    if (argc > 1) {
        if (!game.loadScript(argv[1])) {
            return 1;
        }
    }

    game.run();
    return 0;
}
