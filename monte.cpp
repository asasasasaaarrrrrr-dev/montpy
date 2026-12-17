
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER

#include "raylib.h"

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <unordered_map>
#include <cmath>
#include <algorithm>

struct Building {
    Vector3 position;
    Vector3 size;
    Color color;
};

struct Road {
    Vector3 position;
    Vector2 size;
};

struct Car {
    Vector3 position;
    float rotation = 0;
    float speed = 0;
    Color color = RED;
};

struct NPC {
    Vector3 position;
    float direction = 0;
    float speed = 1;
    Color color = SKYBLUE;
};

struct Platform {
    Vector3 position;
    Vector3 size;
    Color color = GRAY;
};

class MonteGame {
public:
    std::string title = "MONTE GAME";

    std::vector<Building> buildings;
    std::vector<Road> roads;
    std::vector<Car> cars;
    std::vector<NPC> npcs;
    std::vector<Platform> platforms;

    Vector3 player = {0, 1, 18};
    Vector3 velocity = {0, 0, 0};

    float playerYaw = 0;
    float cameraYaw = 0;
    float cameraPitch = 15;

    float carSpeed = 0;

    int currentCar = -1;

    bool has3D = false;
    bool started = false;
    bool night = false;
    bool mouseLocked = false;
    bool showMap = true;

    std::unordered_map<std::string, double> variables;

    Camera3D camera = {};

    // -----------------------------
    // MONTE INTERPRETER
    // -----------------------------

    std::vector<std::string> tokenize(const std::string& line) {
        std::vector<std::string> result;
        std::string current;
        bool quoted = false;

        for (size_t i = 0; i < line.size(); i++) {
            char c = line[i];

            if (c == '"') {
                quoted = !quoted;
                continue;
            }

            if (c == '\\' && quoted && i + 1 < line.size()) {
                char next = line[++i];

                if (next == 'n') current += '\n';
                else if (next == 't') current += '\t';
                else current += next;

                continue;
            }

            if (c == '#' && !quoted) {
                break;
            }

            if (std::isspace(static_cast<unsigned char>(c)) && !quoted) {
                if (!current.empty()) {
                    result.push_back(current);
                    current.clear();
                }
            } else {
                current += c;
            }
        }

        if (!current.empty()) {
            result.push_back(current);
        }

        return result;
    }

    double number(const std::string& value) {
        auto it = variables.find(value);

        if (it != variables.end()) {
            return it->second;
        }

        try {
            return std::stod(value);
        } catch (...) {
            return 0.0;
        }
    }

    void execute(const std::string& line, int lineNumber) {
        auto args = tokenize(line);

        if (args.empty()) return;

        const std::string& command = args[0];

        auto get = [&](int index) -> std::string {
            if (index >= 0 && index < (int)args.size()) {
                return args[index];
            }
            return "";
        };

        auto num = [&](int index) -> float {
            return static_cast<float>(number(get(index)));
        };

        // Output
        if (command == "пиши") {
            std::string output;

            for (size_t i = 1; i < args.size(); i++) {
                if (i > 1) output += " ";

                auto it = variables.find(args[i]);

                if (it != variables.end()) {
                    output += std::to_string(it->second);
                } else {
                    output += args[i];
                }
            }

            std::cout << output << std::endl;
            return;
        }

        // Variables: пусть speed = 7
        if (command == "пусть") {
            if (args.size() >= 4 && args[2] == "=") {
                variables[args[1]] = number(args[3]);
            } else if (args.size() >= 3) {
                variables[args[1]] = number(args[2]);
            } else {
                std::cerr << "MONTE line " << lineNumber
                          << ": неверное объявление переменной\n";
            }
            return;
        }

        // 3D module
        if (command == "добавить" && get(1) == "3D") {
            has3D = true;
            std::cout << "[MONTE] Подключен модуль 3D\n";
            return;
        }

        // Game title
        if (command == "игра" && get(1) == "создать") {
            title = get(2);
            std::cout << "[MONTE] Игра: " << title << "\n";
            return;
        }

        // Player
        if (command == "игрок" && get(1) == "создать") {
            player = {num(2), num(3), num(4)};
            std::cout << "[MONTE] Игрок создан\n";
            return;
        }

        // Building
        if (command == "дом") {
            if (args.size() < 7) {
                std::cerr << "MONTE line " << lineNumber
                          << ": дом требует 6 параметров\n";
                return;
            }

            buildings.push_back({
                {num(1), num(2), num(3)},
                {num(4), num(5), num(6)},
                Color{130, 140, 155, 255}
            });
            return;
        }

        // Road: дорога x z width length
        if (command == "дорога") {
            if (args.size() < 5) {
                std::cerr << "MONTE line " << lineNumber
                          << ": дорога требует 4 параметра\n";
                return;
            }

            roads.push_back({
                {num(1), -0.15f, num(2)},
                {num(3), num(4)}
            });
            return;
        }

        // Car: машина x y z rotation
        if (command == "машина") {
            if (args.size() < 5) {
                std::cerr << "MONTE line " << lineNumber
                          << ": машина требует 4 параметра\n";
                return;
            }

            Color colors[] = {
                RED, BLUE, GREEN, ORANGE, PURPLE, YELLOW
            };

            cars.push_back({
                {num(1), num(2), num(3)},
                num(4),
                0,
                colors[cars.size() % 6]
            });
            return;
        }

        // NPC
        if (command == "npc") {
            if (args.size() < 4) {
                std::cerr << "MONTE line " << lineNumber
                          << ": npc требует 3 параметра\n";
                return;
            }

            npcs.push_back({
                {num(1), num(2), num(3)},
                static_cast<float>(npcs.size() * 45),
                1.2f,
                SKYBLUE
            });
            return;
        }

        // Platform
        if (command == "платформа") {
            if (args.size() < 7) {
                std::cerr << "MONTE line " << lineNumber
                          << ": платформа требует 6 параметров\n";
                return;
            }

            platforms.push_back({
                {num(1), num(2), num(3)},
                {num(4), num(5), num(6)},
                GRAY
            });
            return;
        }

        if (command == "игра" && get(1) == "запустить") {
            started = true;
            std::cout << "[MONTE] Запуск игры...\n";
            return;
        }

        std::cerr << "MONTE line " << lineNumber
                  << ": неизвестная команда: " << command << "\n";
    }

    bool loadScript(const std::string& path) {
        std::ifstream file(path);

        if (!file.is_open()) {
            std::cerr << "MONTE: не удалось открыть файл: "
                      << path << "\n";
            return false;
        }

        std::string line;
        int lineNumber = 0;

        while (std::getline(file, line)) {
            lineNumber++;
            execute(line, lineNumber);
        }

        if (!has3D) {
            std::cerr << "MONTE: добавь команду 'добавить 3D'\n";
            return false;
        }

        if (!started) {
            std::cerr << "MONTE: отсутствует команда 'игра запустить'\n";
            return false;
        }

        return true;
    }

    // -----------------------------
    // CITY GENERATION
    // -----------------------------

    void generateDefaultCity() {
        Color colors[] = {
            {110, 125, 145, 255},
            {145, 130, 120, 255},
            {95, 110, 130, 255},
            {155, 150, 140, 255}
        };

        for (int x = -3; x <= 3; x++) {
            for (int z = -3; z <= 3; z++) {
                if (x == 0 || z == 0) continue;

                float height = 15 + (std::abs(x * 13 + z * 7) % 40);

                buildings.push_back({
                    {(float)x * 65, height / 2, (float)z * 65},
                    {20, height, 20},
                    colors[std::abs(x + z) % 4]
                });
            }
        }

        roads.push_back({{0, -0.15f, 0}, {18, 500}});
        roads.push_back({{0, -0.15f, 0}, {500, 18}});

        for (int i = -3; i <= 3; i++) {
            if (i == 0) continue;

            roads.push_back({
                {(float)i * 65, -0.15f, 0},
                {14, 500}
            });

            roads.push_back({
                {0, -0.15f, (float)i * 65},
                {500, 14}
            });
        }

        cars.push_back({{8, 0.8f, 15}, 0, 0, RED});
        cars.push_back({{-8, 0.8f, -15}, 180, 0, BLUE});
        cars.push_back({{15, 0.8f, 8}, 90, 0, GREEN});
        cars.push_back({{-15, 0.8f, -8}, 270, 0, ORANGE});

        for (int i = 0; i < 10; i++) {
            npcs.push_back({
                {(float)(i * 3 - 15), 0.9f, (float)(i % 3 * 8)},
                (float)(i * 35),
                1.2f,
                (i % 2 == 0) ? SKYBLUE : PINK
            });
        }
    }

    // -----------------------------
    // PLAYER
    // -----------------------------

    void updatePlayer(float dt) {
        if (currentCar >= 0) {
            updateCar(dt);
            return;
        }

        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            DisableCursor();
            mouseLocked = true;
        }

        if (IsKeyPressed(KEY_ESCAPE)) {
            EnableCursor();
            mouseLocked = false;
        }

        if (mouseLocked) {
            Vector2 delta = GetMouseDelta();

            cameraYaw -= delta.x * 0.12f;
            cameraPitch += delta.y * 0.10f;
            cameraPitch = std::max(-5.0f,
                std::min(55.0f, cameraPitch));
        }

        float forward = 0;
        float side = 0;

        if (IsKeyDown(KEY_W)) forward++;
        if (IsKeyDown(KEY_S)) forward--;
        if (IsKeyDown(KEY_D)) side++;
        if (IsKeyDown(KEY_A)) side--;

        float speed = IsKeyDown(KEY_LEFT_SHIFT) ? 11 : 6;

        float yaw = cameraYaw * DEG2RAD;

        Vector3 movement = {
            sinf(yaw) * forward + cosf(yaw) * side,
            0,
            cosf(yaw) * forward - sinf(yaw) * side
        };

        float len = sqrtf(
            movement.x * movement.x +
            movement.z * movement.z
        );

        if (len > 0.001f) {
            movement.x /= len;
            movement.z /= len;

            player.x += movement.x * speed * dt;
            player.z += movement.z * speed * dt;

            playerYaw = atan2f(movement.x, movement.z) * RAD2DEG;
        }

        if (IsKeyPressed(KEY_SPACE) && player.y <= 1.01f) {
            velocity.y = 7.5f;
        }

        velocity.y -= 18 * dt;
        player.y += velocity.y * dt;

        if (player.y < 1) {
            player.y = 1;
            velocity.y = 0;
        }

        if (IsKeyPressed(KEY_E)) {
            for (int i = 0; i < (int)cars.size(); i++) {
                float dx = player.x - cars[i].position.x;
                float dz = player.z - cars[i].position.z;

                if (sqrtf(dx * dx + dz * dz) < 4) {
                    currentCar = i;
                    carSpeed = 0;
                    break;
                }
            }
        }

        float pitch = cameraPitch * DEG2RAD;
        float distance = 7;

        camera.target = {
            player.x,
            player.y + 1,
            player.z
        };

        camera.position = {
            player.x - sinf(yaw) * cosf(pitch) * distance,
            player.y + 2 + sinf(pitch) * distance,
            player.z - cosf(yaw) * cosf(pitch) * distance
        };
    }

    void updateCar(float dt) {
        Car& car = cars[currentCar];

        if (IsKeyPressed(KEY_E)) {
            player = {car.position.x + 3, 1, car.position.z};
            currentCar = -1;
            carSpeed = 0;
            return;
        }

        float acceleration = 0;

        if (IsKeyDown(KEY_W)) acceleration += 24;
        if (IsKeyDown(KEY_S)) acceleration -= 16;

        carSpeed += acceleration * dt;
        carSpeed *= 0.985f;
        carSpeed = std::max(-12.0f,
            std::min(32.0f, carSpeed));

        float steering = 0;

        if (IsKeyDown(KEY_A)) steering -= 1;
        if (IsKeyDown(KEY_D)) steering += 1;

        if (fabsf(carSpeed) > 0.5f) {
            car.rotation += steering * 100 * dt *
                (carSpeed > 0 ? 1 : -1);
        }

        float angle = car.rotation * DEG2RAD;

        car.position.x += sinf(angle) * carSpeed * dt;
        car.position.z += cosf(angle) * carSpeed * dt;

        player = {car.position.x, 1, car.position.z};

        camera.target = {
            car.position.x,
            car.position.y + 1,
            car.position.z
        };

        camera.position = {
            car.position.x - sinf(angle) * 10,
            car.position.y + 6,
            car.position.z - cosf(angle) * 10
        };
    }

    // -----------------------------
    // RENDERING
    // -----------------------------

    void drawRoads() {
        for (const Road& road : roads) {
            DrawCube(
                road.position,
                road.size.x,
                0.2f,
                road.size.y,
                {48, 50, 55, 255}
            );
        }

        for (int i = -12; i <= 12; i++) {
            DrawCube(
                {(float)i * 18, -0.035f, 0},
                5, 0.02f, 0.2f, WHITE
            );

            DrawCube(
                {0, -0.035f, (float)i * 18},
                0.2f, 0.02f, 5, WHITE
            );
        }
    }

    void drawBuildings() {
        for (const Building& b : buildings) {
            DrawCube(
                b.position,
                b.size.x,
                b.size.y,
                b.size.z,
                b.color
            );

            DrawCubeWires(
                b.position,
                b.size.x,
                b.size.y,
                b.size.z,
                DARKGRAY
            );

            for (float y = 3; y < b.size.y - 1; y += 4) {
                for (float x = -b.size.x / 2 + 2;
                     x < b.size.x / 2 - 1; x += 4) {

                    DrawCube({
                        b.position.x + x,
                        y,
                        b.position.z + b.size.z / 2 + 0.05f
                    }, 1.5f, 2, 0.08f,
                    night ? GOLD : SKYBLUE);
                }
            }
        }
    }

    void drawCars() {
        for (const Car& car : cars) {
            float angle = car.rotation * DEG2RAD;

            DrawCube(
                car.position,
                2.2f, 0.8f, 4,
                car.color
            );

            DrawCube(
                {car.position.x, car.position.y + 0.6f,
                 car.position.z},
                1.7f, 0.6f, 2,
                SKYBLUE
            );

            for (int side : {-1, 1}) {
                float sx = cosf(angle) * side;
                float sz = -sinf(angle) * side;

                DrawCube({
                    car.position.x + sx,
                    0.35f,
                    car.position.z + sz
                }, 0.35f, 0.55f, 0.8f, BLACK);
            }
        }
    }

    void drawNPCs() {
        for (const NPC& npc : npcs) {
            DrawCylinder(
                npc.position,
                0.35f, 0.35f, 1.4f, 8,
                npc.color
            );

            DrawSphere({
                npc.position.x,
                npc.position.y + 0.95f,
                npc.position.z
            }, 0.3f, BEIGE);
        }
    }

    void drawPlayer() {
        if (currentCar >= 0) return;

        DrawCylinder(
            player,
            0.35f, 0.35f, 1.2f, 8, BLUE
        );

        DrawSphere({
            player.x,
            player.y + 0.85f,
            player.z
        }, 0.3f, BEIGE);
    }

    void updateNPCs(float dt) {
        for (NPC& npc : npcs) {
            npc.direction += sinf((float)GetTime() + npc.speed) * 10 * dt;

            float angle = npc.direction * DEG2RAD;

            npc.position.x += cosf(angle) * npc.speed * dt;
            npc.position.z += sinf(angle) * npc.speed * dt;

            if (fabsf(npc.position.x) > 25) npc.direction += 180;
            if (fabsf(npc.position.z) > 25) npc.direction += 180;
        }
    }

    void drawMinimap() {
        if (!showMap) return;

        int size = 170;
        int x = GetScreenWidth() - size - 20;
        int y = 20;

        DrawRectangle(x, y, size, size, Fade(BLACK, 0.75f));
        DrawRectangleLines(x, y, size, size, WHITE);

        DrawRectangle(x + size / 2 - 5, y, 10, size, DARKGRAY);
        DrawRectangle(x, y + size / 2 - 5, size, 10, DARKGRAY);

        int px = x + size / 2 + (int)(player.x * 0.7f);
        int py = y + size / 2 + (int)(player.z * 0.7f);

        DrawCircle(px, py, 5, GREEN);

        for (const Car& car : cars) {
            int cx = x + size / 2 + (int)(car.position.x * 0.7f);
            int cy = y + size / 2 + (int)(car.position.z * 0.7f);

            DrawCircle(cx, cy, 3, RED);
        }

        DrawTextEx(GetFontDefault(), "MAP",
            { (float)x + 7, (float)y + 7 }, 13, 1, WHITE);
    }

    void drawHUD() {
        DrawRectangle(15, 15, 250, 105, Fade(BLACK, 0.7f));

        DrawTextEx(GetFontDefault(), title.c_str(),
            {28, 25}, 23, 1, SKYBLUE);

        const char* mode = currentCar >= 0
            ? "MODE: DRIVING"
            : "MODE: WALKING";

        DrawTextEx(GetFontDefault(), mode,
            {28, 58}, 16, 1, WHITE);

        DrawTextEx(GetFontDefault(),
            night ? "TIME: NIGHT" : "TIME: DAY",
            {28, 84}, 16, 1, YELLOW);

        DrawTextEx(GetFontDefault(),
            currentCar >= 0
                ? "W/S DRIVE | A/D TURN | E EXIT"
                : "WASD MOVE | SPACE JUMP | E CAR",
            {15, (float)GetScreenHeight() - 48},
            16, 1, WHITE);

        DrawTextEx(GetFontDefault(),
            "SHIFT RUN | N DAY/NIGHT | M MAP | ESC CURSOR",
            {15, (float)GetScreenHeight() - 25},
            14, 1, YELLOW);

        drawMinimap();
    }

    // -----------------------------
    // GAME LOOP
    // -----------------------------

    void run() {
        InitWindow(1280, 720, title.c_str());
        SetTargetFPS(60);
        SetExitKey(KEY_NULL);

        camera.position = {0, 5, 10};
        camera.target = player;
        camera.up = {0, 1, 0};
        camera.fovy = 65;
        camera.projection = CAMERA_PERSPECTIVE;

        if (buildings.empty() && roads.empty()) {
            generateDefaultCity();
        }

        while (!WindowShouldClose()) {
            float dt = GetFrameTime();

            if (IsKeyPressed(KEY_N)) night = !night;
            if (IsKeyPressed(KEY_M)) showMap = !showMap;

            updatePlayer(dt);
            updateNPCs(dt);

            Color sky = night
                ? Color{12, 17, 35, 255}
                : Color{115, 180, 230, 255};

            BeginDrawing();
            ClearBackground(sky);

            BeginMode3D(camera);

            DrawPlane(
                {0, -0.3f, 0},
                {600, 600},
                night
                    ? Color{30, 40, 35, 255}
                    : Color{75, 125, 70, 255}
            );

            drawRoads();
            drawBuildings();
            drawCars();
            drawNPCs();
            drawPlayer();

            for (const Platform& p : platforms) {
                DrawCube(
                    p.position,
                    p.size.x,
                    p.size.y,
                    p.size.z,
                    p.color
                );
            }

            EndMode3D();

            drawHUD();

            EndDrawing();
        }

        if (mouseLocked) EnableCursor();

        CloseWindow();
    }
};

int main(int argc, char** argv) {
    std::cout << "MONTE v0.3\n";
    std::cout << "MONTE Interpreter + 3D Engine\n\n";

    if (argc < 2) {
        std::cout << "Usage: monte.exe game.mtx\n";
        std::cout << "Example: monte.exe game.mtx\n";
        return 1;
    }

    MonteGame game;

    if (!game.loadScript(argv[1])) {
        return 1;
    }

    game.run();

    return 0;
}
