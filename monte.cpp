
#include "raylib.h"

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <stdexcept>
#include <cmath>

#ifdef _WIN32
#include <windows.h>
#endif

struct Block {
    Vector3 position;
    Vector3 size;
};

class MonteGame {
private:
    std::string title = "MONTE CUBE";

    bool has3D = false;
    bool started = false;
    bool grounded = false;
    bool won = false;
    bool mouseCaptured = false;

    Vector3 player = {0, 0.5f, 2};
    Vector3 spawn = {0, 0.5f, 2};
    Vector3 velocity = {0, 0, 0};

    float playerSize = 1.0f;
    float speed = 7.0f;
    float jumpPower = 9.0f;

    float yaw = 0.0f;
    float pitch = -10.0f;
    float mouseSensitivity = 0.12f;

    int deaths = 0;

    std::vector<Block> platforms;
    std::vector<Block> hazards;

    Block finish = {
        {-1, 0.5f, -29},
        {2, 2, 2}
    };

    static bool overlap(
        float aMin, float aMax,
        float bMin, float bMax
    ) {
        return aMax > bMin && aMin < bMax;
    }

    bool intersects(
        Vector3 a, Vector3 as,
        Vector3 b, Vector3 bs
    ) {
        return
            overlap(a.x - as.x / 2, a.x + as.x / 2,
                    b.x - bs.x / 2, b.x + bs.x / 2) &&
            overlap(a.y - as.y / 2, a.y + as.y / 2,
                    b.y - bs.y / 2, b.y + bs.y / 2) &&
            overlap(a.z - as.z / 2, a.z + as.z / 2,
                    b.z - bs.z / 2, b.z + bs.z / 2);
    }

    void resetPlayer() {
        player = spawn;
        velocity = {0, 0, 0};
        grounded = false;
        yaw = 0;
        pitch = -10;
        deaths++;
    }

    void loadScript(const std::string& filename) {
        std::ifstream file(filename);

        if (!file)
            throw std::runtime_error(
                "Не удалось открыть: " + filename
            );

        std::string line;

        while (std::getline(file, line)) {
            std::istringstream input(line);
            std::string command;

            if (!(input >> command))
                continue;

            if (command[0] == '#')
                continue;

            if (command == "добавить") {
                std::string module;
                input >> module;

                if (module == "3D")
                    has3D = true;
                else
                    throw std::runtime_error(
                        "Неизвестный модуль: " + module
                    );
            }
            else if (command == "игра") {
                std::string action;
                input >> action;

                if (action == "создать") {
                    std::getline(input, title);
                    if (!title.empty() && title.front() == ' ')
                        title.erase(0, 1);

                    if (title.size() >= 2 &&
                        title.front() == '"' &&
                        title.back() == '"') {
                        title = title.substr(1, title.size() - 2);
                    }
                }
                else if (action == "запустить") {
                    started = true;
                }
            }
            else if (command == "игрок") {
                std::string action;
                input >> action;

                if (action == "создать") {
                    input >> spawn.x >> spawn.y >> spawn.z;
                    player = spawn;
                }
            }
            else if (command == "платформа") {
                Block b;

                if (input >> b.position.x
                          >> b.position.y
                          >> b.position.z
                          >> b.size.x
                          >> b.size.y
                          >> b.size.z) {
                    platforms.push_back(b);
                }
            }
            else if (command == "опасность") {
                Block b;

                if (input >> b.position.x
                          >> b.position.y
                          >> b.position.z
                          >> b.size.x
                          >> b.size.y
                          >> b.size.z) {
                    hazards.push_back(b);
                }
            }
            else if (command == "финиш") {
                input >> finish.position.x
                      >> finish.position.y
                      >> finish.position.z
                      >> finish.size.x
                      >> finish.size.y
                      >> finish.size.z;
            }
            else {
                throw std::runtime_error(
                    "Неизвестная команда: " + command
                );
            }
        }

        if (!has3D)
            throw std::runtime_error(
                "Подключи модуль: добавить 3D"
            );

        if (!started)
            throw std::runtime_error(
                "Добавь команду: игра запустить"
            );

        if (platforms.empty())
            throw std::runtime_error(
                "В игре нет платформ"
            );
    }

    void update(float dt) {
        if (won)
            return;

        // Захват мыши
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
            !mouseCaptured) {
            mouseCaptured = true;
            DisableCursor();
        }

        // Освобождение мыши
        if (IsKeyPressed(KEY_ESCAPE)) {
            mouseCaptured = false;
            EnableCursor();
        }

        // Вращение камеры мышью
        if (mouseCaptured) {
            Vector2 mouse = GetMouseDelta();

            yaw -= mouse.x * mouseSensitivity;
            pitch -= mouse.y * mouseSensitivity;

            if (pitch < -85) pitch = -85;
            if (pitch > 85) pitch = 85;
        }

        // WASD
        float moveX = 0;
        float moveZ = 0;

        if (IsKeyDown(KEY_A)) moveX -= 1;
        if (IsKeyDown(KEY_D)) moveX += 1;
        if (IsKeyDown(KEY_W)) moveZ += 1;
        if (IsKeyDown(KEY_S)) moveZ -= 1;

        float yawRad = yaw * DEG2RAD;

        float forwardX = sinf(yawRad);
        float forwardZ = -cosf(yawRad);

        float rightX = cosf(yawRad);
        float rightZ = sinf(yawRad);

        float dx = rightX * moveX + forwardX * moveZ;
        float dz = rightZ * moveX + forwardZ * moveZ;

        float len = sqrtf(dx * dx + dz * dz);

        if (len > 0) {
            dx /= len;
            dz /= len;
        }

        float currentSpeed =
            IsKeyDown(KEY_LEFT_SHIFT) ? speed * 1.7f : speed;

        player.x += dx * currentSpeed * dt;
        player.z += dz * currentSpeed * dt;

        // Прыжок
        if (IsKeyPressed(KEY_SPACE) && grounded) {
            velocity.y = jumpPower;
            grounded = false;
        }

        // Гравитация
        float oldBottom = player.y - playerSize / 2;

        velocity.y -= 22.0f * dt;
        player.y += velocity.y * dt;

        grounded = false;

        // Столкновение с платформами
        if (velocity.y <= 0) {
            for (const Block& p : platforms) {
                float top = p.position.y + p.size.y / 2;
                float bottom = player.y - playerSize / 2;

                bool insideX = overlap(
                    player.x - playerSize / 2,
                    player.x + playerSize / 2,
                    p.position.x - p.size.x / 2,
                    p.position.x + p.size.x / 2
                );

                bool insideZ = overlap(
                    player.z - playerSize / 2,
                    player.z + playerSize / 2,
                    p.position.z - p.size.z / 2,
                    p.position.z + p.size.z / 2
                );

                if (insideX && insideZ &&
                    oldBottom >= top - 0.08f &&
                    bottom <= top) {

                    player.y = top + playerSize / 2;
                    velocity.y = 0;
                    grounded = true;
                }
            }
        }

        // Опасные блоки
        for (const Block& h : hazards) {
            if (intersects(
                player,
                {playerSize, playerSize, playerSize},
                h.position,
                h.size
            )) {
                resetPlayer();
                return;
            }
        }

        // Финиш
        if (intersects(
            player,
            {playerSize, playerSize, playerSize},
            finish.position,
            finish.size
        )) {
            won = true;
            mouseCaptured = false;
            EnableCursor();
        }

        // Падение
        if (player.y < -15) {
            resetPlayer();
        }
    }

    void drawWorld() {
        DrawPlane(
            {0, -2, 0},
            {100, 100},
            DARKGRAY
        );

        for (const Block& p : platforms) {
            DrawCubeV(p.position, p.size, GREEN);
            DrawCubeWiresV(p.position, p.size, DARKGREEN);
        }

        for (const Block& h : hazards) {
            DrawCubeV(h.position, h.size, RED);
            DrawCubeWiresV(h.position, h.size, MAROON);
        }

        DrawCubeV(finish.position, finish.size, GOLD);
        DrawCubeWiresV(finish.position, finish.size, ORANGE);
    }

    void gameLoop() {
        InitWindow(1280, 720, title.c_str());

        SetTargetFPS(60);
        SetExitKey(KEY_NULL);

        EnableCursor();

        Camera3D camera = {};
        camera.position = {0, 1, 2};
        camera.target = {0, 1, -1};
        camera.up = {0, 1, 0};
        camera.fovy = 75;
        camera.projection = CAMERA_PERSPECTIVE;

        while (!WindowShouldClose()) {
            float dt = GetFrameTime();

            if (dt > 0.05f)
                dt = 0.05f;

            update(dt);

            float yawRad = yaw * DEG2RAD;
            float pitchRad = pitch * DEG2RAD;

            // Камера от первого лица
            camera.position = {
                player.x,
                player.y + 0.35f,
                player.z
            };

            camera.target = {
                player.x + sinf(yawRad) * cosf(pitchRad),
                player.y + 0.35f + sinf(pitchRad),
                player.z - cosf(yawRad) * cosf(pitchRad)
            };

            BeginDrawing();
            ClearBackground({20, 22, 35, 255});

            BeginMode3D(camera);
            drawWorld();
            EndMode3D();

            DrawText(title.c_str(), 20, 20, 28, WHITE);
            DrawText("WASD - MOVE", 20, 60, 18, LIGHTGRAY);
            DrawText("SPACE - JUMP", 20, 85, 18, LIGHTGRAY);
            DrawText("SHIFT - SPRINT", 20, 110, 18, LIGHTGRAY);

            DrawText(
                TextFormat("FALLS: %i", deaths),
                20, 145, 20, YELLOW
            );

            if (!mouseCaptured && !won) {
                DrawRectangle(
                    390, 320, 500, 60,
                    {0, 0, 0, 180}
                );

                DrawText(
                    "CLICK TO CAPTURE MOUSE",
                    430, 337, 25, WHITE
                );
            }

            // Прицел
            DrawLine(
                632, 360, 648, 360,
                WHITE
            );
            DrawLine(
                640, 352, 640, 368,
                WHITE
            );

            if (won) {
                DrawRectangle(
                    0, 0, 1280, 720,
                    {0, 0, 0, 170}
                );

                DrawText(
                    "LEVEL COMPLETE!",
                    350, 280, 55, GOLD
                );

                DrawText(
                    "Press ESC to release mouse",
                    420, 355, 25, WHITE
                );
            }

            EndDrawing();
        }

        EnableCursor();
        CloseWindow();
    }

public:
    void run(const std::string& filename) {
        loadScript(filename);

        std::cout << "MONTE v0.4\n";
        std::cout << "Игра: " << title << '\n';
        std::cout << "Запуск 3D-движка...\n";

        gameLoop();
    }
};

int main(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    if (argc < 2) {
        std::cout << "MONTE v0.4\n";
        std::cout << "Использование: monte.exe game.mtx\n";
        return 0;
    }

    try {
        MonteGame game;
        game.run(argv[1]);
    }
    catch (const std::exception& e) {
        std::cerr << "Ошибка MONTE: " << e.what() << '\n';
        return 1;
    }

    return 0;
}
