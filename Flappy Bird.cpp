#include <SFML/Audio.hpp>
#include <SFML/Graphics.hpp>

#include <array>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

struct Rect
{
    float x;
    float y;
    float w;
    float h;
};

static bool intersects(const Rect& a, const Rect& b)
{
    return a.x < (b.x + b.w) && (a.x + a.w) > b.x && a.y < (b.y + b.h) && (a.y + a.h) > b.y;
}

static bool loadTexture(sf::Texture& texture, const std::string& path)
{
    if (!texture.loadFromFile(path))
    {
        std::cerr << "Failed to load texture: " << path << '\n';
        return false;
    }
    return true;
}

static bool loadSoundBuffer(sf::SoundBuffer& buffer, const std::string& path)
{
    if (!buffer.loadFromFile(path))
    {
        std::cerr << "Failed to load audio: " << path << '\n';
        return false;
    }
    return true;
}

#ifdef _WIN32
static bool loadIconPixelsFromIco(const std::string& path, sf::Vector2u& size, std::vector<std::uint8_t>& rgbaPixels)
{
    const std::wstring widePath(path.begin(), path.end());
    HICON icon = static_cast<HICON>(LoadImageW(nullptr, widePath.c_str(), IMAGE_ICON, 0, 0, LR_LOADFROMFILE));
    if (!icon)
    {
        return false;
    }

    ICONINFO iconInfo{};
    if (!GetIconInfo(icon, &iconInfo))
    {
        DestroyIcon(icon);
        return false;
    }

    BITMAP bm{};
    HBITMAP sourceBitmap = iconInfo.hbmColor ? iconInfo.hbmColor : iconInfo.hbmMask;
    if (!sourceBitmap || !GetObject(sourceBitmap, sizeof(BITMAP), &bm))
    {
        if (iconInfo.hbmColor)
            DeleteObject(iconInfo.hbmColor);
        if (iconInfo.hbmMask)
            DeleteObject(iconInfo.hbmMask);
        DestroyIcon(icon);
        return false;
    }

    const int width = bm.bmWidth;
    const int height = iconInfo.hbmColor ? bm.bmHeight : (bm.bmHeight / 2);
    if (width <= 0 || height <= 0)
    {
        if (iconInfo.hbmColor)
            DeleteObject(iconInfo.hbmColor);
        if (iconInfo.hbmMask)
            DeleteObject(iconInfo.hbmMask);
        DestroyIcon(icon);
        return false;
    }

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = -height;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    HDC screenDC = GetDC(nullptr);
    HDC memDC = CreateCompatibleDC(screenDC);
    void* dibBits = nullptr;
    HBITMAP dib = CreateDIBSection(memDC, &bmi, DIB_RGB_COLORS, &dibBits, nullptr, 0);
    if (!screenDC || !memDC || !dib || !dibBits)
    {
        if (dib)
            DeleteObject(dib);
        if (memDC)
            DeleteDC(memDC);
        if (screenDC)
            ReleaseDC(nullptr, screenDC);
        if (iconInfo.hbmColor)
            DeleteObject(iconInfo.hbmColor);
        if (iconInfo.hbmMask)
            DeleteObject(iconInfo.hbmMask);
        DestroyIcon(icon);
        return false;
    }

    const auto oldObject = SelectObject(memDC, dib);
    std::memset(dibBits, 0, static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4U);
    DrawIconEx(memDC, 0, 0, icon, width, height, 0, nullptr, DI_NORMAL);

    const auto* bgra = static_cast<const std::uint8_t*>(dibBits);
    rgbaPixels.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4U);
    for (std::size_t i = 0; i < rgbaPixels.size(); i += 4)
    {
        rgbaPixels[i] = bgra[i + 2];
        rgbaPixels[i + 1] = bgra[i + 1];
        rgbaPixels[i + 2] = bgra[i];
        rgbaPixels[i + 3] = bgra[i + 3];
    }

    size = sf::Vector2u(static_cast<unsigned int>(width), static_cast<unsigned int>(height));

    SelectObject(memDC, oldObject);
    DeleteObject(dib);
    DeleteDC(memDC);
    ReleaseDC(nullptr, screenDC);
    if (iconInfo.hbmColor)
        DeleteObject(iconInfo.hbmColor);
    if (iconInfo.hbmMask)
        DeleteObject(iconInfo.hbmMask);
    DestroyIcon(icon);
    return true;
}
#endif

struct PipePair
{
    float x = 0.f;
    float gapCenterY = 0.f;
    bool scored = false;
};

enum class GameState
{
    Ready,
    Running,
    GameOver
};

enum class PlatformType
{
    Windows,
    Android,
    Other
};

enum class PhysicsStyle
{
    Realism,
    Exaggeration,
    Comic,
    Cartoonish
};

struct DeathPhysicsSettings
{
    float gravityMin;
    float gravityMax;
    float xVelMin;
    float xVelMax;
    float spinMin;
    float spinMax;
    float xDamp;
    float spinDamp;
};

static constexpr PlatformType detectedPlatform =
#if defined(__ANDROID__)
    PlatformType::Android;
#elif defined(_WIN32)
    PlatformType::Windows;
#else
    PlatformType::Other;
#endif

static const char* platformName(PlatformType platform)
{
    switch (platform)
    {
    case PlatformType::Windows:
        return "Windows";
    case PlatformType::Android:
        return "Android";
    default:
        return "Other";
    }
}

static const char* physicsStyleName(PhysicsStyle style)
{
    switch (style)
    {
    case PhysicsStyle::Realism:
        return "Realism";
    case PhysicsStyle::Exaggeration:
        return "Exaggeration";
    case PhysicsStyle::Comic:
        return "Comic";
    default:
        return "Cartoonish";
    }
}

static PhysicsStyle nextPhysicsStyle(PhysicsStyle style)
{
    switch (style)
    {
    case PhysicsStyle::Realism:
        return PhysicsStyle::Exaggeration;
    case PhysicsStyle::Exaggeration:
        return PhysicsStyle::Comic;
    case PhysicsStyle::Comic:
        return PhysicsStyle::Cartoonish;
    default:
        return PhysicsStyle::Realism;
    }
}

static DeathPhysicsSettings deathSettingsFor(PhysicsStyle style)
{
    switch (style)
    {
    case PhysicsStyle::Realism:
        return {0.95f, 1.25f, -55.f, 55.f, -320.f, 320.f, 0.85f, 1.35f};
    case PhysicsStyle::Exaggeration:
        return {1.6f, 2.6f, -260.f, 260.f, -1600.f, 1600.f, 0.25f, 0.35f};
    case PhysicsStyle::Comic:
        return {1.1f, 1.9f, -320.f, 320.f, -2200.f, 2200.f, 0.18f, 0.28f};
    default:
        return {1.3f, 2.1f, -200.f, 200.f, -1200.f, 1200.f, 0.35f, 0.5f};
    }
}

int main()
{
    constexpr unsigned int gameWidth = 288;
    constexpr unsigned int gameHeight = 512;
    constexpr unsigned int windowScale = 2;
    constexpr unsigned int windowWidth = gameWidth * windowScale;
    constexpr unsigned int windowHeight = gameHeight * windowScale;
    constexpr float birdStartX = 58.f;
    constexpr float gravity = 900.f;
    constexpr float flapVelocity = -290.f;
    constexpr float pipeSpeed = 120.f;
    constexpr float backgroundSpeed = 35.f;
    constexpr float dayNightHoldSeconds = 7.f;
    constexpr float dayNightFadeSeconds = 3.5f;
    constexpr float pipeSpawnSeconds = 1.4f;
    constexpr float pipeGapSize = 115.f;
    constexpr float minGapCenterY = 120.f;

    sf::RenderWindow window(sf::VideoMode({windowWidth, windowHeight}), "Flappy Bird");
    window.setFramerateLimit(60);
    window.setView(sf::View(sf::FloatRect({0.f, 0.f}, {static_cast<float>(gameWidth), static_cast<float>(gameHeight)})));
    std::cout << "Detected platform: " << platformName(detectedPlatform) << '\n';

    bool iconSet = false;
    sf::Image iconImage;
    if (iconImage.loadFromFile("favicon.ico"))
    {
        window.setIcon(iconImage);
        iconSet = true;
    }

#ifdef _WIN32
    if (!iconSet)
    {
        sf::Vector2u iconSize{};
        std::vector<std::uint8_t> iconPixels;
        if (loadIconPixelsFromIco("favicon.ico", iconSize, iconPixels))
        {
            window.setIcon(iconSize, iconPixels.data());
            iconSet = true;
        }
    }
#endif

    if (!iconSet)
    {
        std::cerr << "Warning: could not load window icon from favicon.ico\n";
    }

    sf::Texture backgroundDayTexture;
    sf::Texture backgroundNightTexture;
    sf::Texture baseTexture;
    sf::Texture messageTexture;
    sf::Texture gameOverTexture;
    sf::Texture pipeTexture;

    std::array<std::array<sf::Texture, 3>, 3> birdTextures;
    std::array<sf::Texture, 10> digitTextures;

    if (!loadTexture(backgroundDayTexture, "Sprites/background-day.png") ||
        !loadTexture(backgroundNightTexture, "Sprites/background-night.png") ||
        !loadTexture(baseTexture, "Sprites/base.png") ||
        !loadTexture(messageTexture, "Sprites/message.png") ||
        !loadTexture(gameOverTexture, "Sprites/gameover.png") ||
        !loadTexture(pipeTexture, "Sprites/pipe-green.png") ||
        !loadTexture(birdTextures[0][0], "Sprites/bluebird-downflap.png") ||
        !loadTexture(birdTextures[0][1], "Sprites/bluebird-midflap.png") ||
        !loadTexture(birdTextures[0][2], "Sprites/bluebird-upflap.png") ||
        !loadTexture(birdTextures[1][0], "Sprites/redbird-downflap.png") ||
        !loadTexture(birdTextures[1][1], "Sprites/redbird-midflap.png") ||
        !loadTexture(birdTextures[1][2], "Sprites/redbird-upflap.png") ||
        !loadTexture(birdTextures[2][0], "Sprites/yellowbird-downflap.png") ||
        !loadTexture(birdTextures[2][1], "Sprites/yellowbird-midflap.png") ||
        !loadTexture(birdTextures[2][2], "Sprites/yellowbird-upflap.png"))
    {
        return 1;
    }

    for (int i = 0; i < 10; ++i)
    {
        const std::string path = "Sprites/" + std::to_string(i) + ".png";
        if (!loadTexture(digitTextures[static_cast<std::size_t>(i)], path))
        {
            return 1;
        }
    }

    sf::SoundBuffer wingBuffer;
    sf::SoundBuffer pointBuffer;
    sf::SoundBuffer hitBuffer;
    sf::SoundBuffer dieBuffer;
    sf::SoundBuffer swooshBuffer;

    if (!loadSoundBuffer(wingBuffer, "Audio/wing.ogg") ||
        !loadSoundBuffer(pointBuffer, "Audio/point.ogg") ||
        !loadSoundBuffer(hitBuffer, "Audio/hit.ogg") ||
        !loadSoundBuffer(dieBuffer, "Audio/die.ogg") ||
        !loadSoundBuffer(swooshBuffer, "Audio/swoosh.ogg"))
    {
        return 1;
    }

    sf::Sound wingSound(wingBuffer);
    sf::Sound pointSound(pointBuffer);
    sf::Sound hitSound(hitBuffer);
    sf::Sound dieSound(dieBuffer);
    sf::Sound swooshSound(swooshBuffer);

    sf::Sprite backgroundDay(backgroundDayTexture);
    sf::Sprite backgroundNight(backgroundNightTexture);
    sf::Sprite base(baseTexture);
    sf::Sprite message(messageTexture);
    sf::Sprite gameOver(gameOverTexture);
    sf::Sprite bird(birdTextures[0][1]);
    sf::Sprite pipeBottom(pipeTexture);
    sf::Sprite pipeTop(pipeTexture);
    pipeTop.setScale({1.f, -1.f});

    const float groundY = static_cast<float>(gameHeight - baseTexture.getSize().y);
    const float backgroundWidth = static_cast<float>(backgroundDayTexture.getSize().x);
    const float maxGapCenterY = groundY - 130.f;
    const float birdWidth = static_cast<float>(birdTextures[0][0].getSize().x);
    const float birdHeight = static_cast<float>(birdTextures[0][0].getSize().y);
    const float pipeWidth = static_cast<float>(pipeTexture.getSize().x);

    message.setPosition({
        (static_cast<float>(gameWidth) - static_cast<float>(messageTexture.getSize().x)) * 0.5f,
        70.f
    });
    gameOver.setPosition({
        (static_cast<float>(gameWidth) - static_cast<float>(gameOverTexture.getSize().x)) * 0.5f,
        75.f
    });

    std::mt19937 rng(std::random_device{}());
    std::uniform_real_distribution<float> gapDistribution(minGapCenterY, maxGapCenterY);
    std::uniform_int_distribution<int> birdColorDistribution(0, 2);

    GameState gameState = GameState::Ready;
    std::vector<PipePair> pipes;

    float birdXPos = birdStartX;
    float birdY = 220.f;
    float birdVelocity = 0.f;
    float birdVelocityX = 0.f;
    float birdAngularVelocity = 0.f;
    float deathGravityScale = 1.f;
    float backgroundOffset = 0.f;
    float dayNightTimer = 0.f;
    float baseOffset = 0.f;
    float pipeSpawnTimer = 0.f;
    float animationTimer = 0.f;
    int animationFrame = 0;
    int score = 0;
    int birdColor = 0;
    float birdAngle = 0.f;
    bool spaceHeld = false;
    bool mouseHeld = false;
    bool styleKeyHeld = false;
    bool queuedDieSound = false;
    float readyBobTime = 0.f;
    PhysicsStyle physicsStyle = PhysicsStyle::Realism;
    DeathPhysicsSettings activeDeathSettings = deathSettingsFor(physicsStyle);

    auto randomRange = [&](float minValue, float maxValue)
    {
        std::uniform_real_distribution<float> dist(minValue, maxValue);
        return dist(rng);
    };

    auto resetGame = [&]()
    {
        pipes.clear();
        birdXPos = birdStartX;
        birdY = 220.f;
        birdVelocity = 0.f;
        birdVelocityX = 0.f;
        birdAngularVelocity = 0.f;
        deathGravityScale = 1.f;
        backgroundOffset = 0.f;
        dayNightTimer = 0.f;
        baseOffset = 0.f;
        pipeSpawnTimer = 0.f;
        animationTimer = 0.f;
        animationFrame = 1;
        score = 0;
        birdColor = birdColorDistribution(rng);
        birdAngle = 0.f;
        readyBobTime = 0.f;
        queuedDieSound = false;
        gameState = GameState::Ready;
    };

    auto spawnPipe = [&]()
    {
        PipePair pair;
        pair.x = static_cast<float>(gameWidth) + 30.f;
        pair.gapCenterY = gapDistribution(rng);
        pair.scored = false;
        pipes.push_back(pair);
    };

    auto triggerGameOver = [&]()
    {
        if (gameState == GameState::GameOver)
        {
            return;
        }
        gameState = GameState::GameOver;
        activeDeathSettings = deathSettingsFor(physicsStyle);
        birdVelocityX = randomRange(activeDeathSettings.xVelMin, activeDeathSettings.xVelMax);
        birdAngularVelocity = randomRange(activeDeathSettings.spinMin, activeDeathSettings.spinMax);
        deathGravityScale = randomRange(activeDeathSettings.gravityMin, activeDeathSettings.gravityMax);
        hitSound.play();
        queuedDieSound = true;
    };

    resetGame();

    sf::Clock frameClock;

    while (window.isOpen())
    {
        bool touchPressedThisFrame = false;
        while (auto event = window.pollEvent())
        {
            if (event->is<sf::Event::Closed>())
            {
                window.close();
            }
            else if (event->is<sf::Event::TouchBegan>())
            {
                touchPressedThisFrame = true;
            }
        }

        float dt = frameClock.restart().asSeconds();
        if (dt > 0.033f)
        {
            dt = 0.033f;
        }

        dayNightTimer += dt;
        const float dayNightCycleLength = (dayNightHoldSeconds * 2.f) + (dayNightFadeSeconds * 2.f);
        if (dayNightTimer >= dayNightCycleLength)
        {
            dayNightTimer = std::fmod(dayNightTimer, dayNightCycleLength);
        }

        float dayAlpha = 255.f;
        float nightAlpha = 0.f;
        if (dayNightTimer < dayNightHoldSeconds)
        {
            dayAlpha = 255.f;
            nightAlpha = 0.f;
        }
        else if (dayNightTimer < (dayNightHoldSeconds + dayNightFadeSeconds))
        {
            const float t = (dayNightTimer - dayNightHoldSeconds) / dayNightFadeSeconds;
            dayAlpha = (1.f - t) * 255.f;
            nightAlpha = t * 255.f;
        }
        else if (dayNightTimer < (dayNightHoldSeconds + dayNightFadeSeconds + dayNightHoldSeconds))
        {
            dayAlpha = 0.f;
            nightAlpha = 255.f;
        }
        else
        {
            const float t = (dayNightTimer - (dayNightHoldSeconds + dayNightFadeSeconds + dayNightHoldSeconds)) /
                            dayNightFadeSeconds;
            dayAlpha = t * 255.f;
            nightAlpha = (1.f - t) * 255.f;
        }

        const std::uint8_t dayAlphaByte =
            static_cast<std::uint8_t>(std::clamp(dayAlpha, 0.f, 255.f));
        const std::uint8_t nightAlphaByte =
            static_cast<std::uint8_t>(std::clamp(nightAlpha, 0.f, 255.f));

        backgroundDay.setColor(sf::Color(255, 255, 255, dayAlphaByte));
        backgroundNight.setColor(sf::Color(255, 255, 255, nightAlphaByte));

        bool flapPressed = false;
        if (detectedPlatform == PlatformType::Android)
        {
            flapPressed = touchPressedThisFrame;
        }
        else
        {
            const bool spaceNow = sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Space);
            const bool mouseNow = sf::Mouse::isButtonPressed(sf::Mouse::Button::Left);
            const bool styleNow = sf::Keyboard::isKeyPressed(sf::Keyboard::Key::P);
            flapPressed = (spaceNow && !spaceHeld) || (mouseNow && !mouseHeld);
            spaceHeld = spaceNow;
            mouseHeld = mouseNow;

            if (styleNow && !styleKeyHeld)
            {
                physicsStyle = nextPhysicsStyle(physicsStyle);
                std::cout << "Physics style: " << physicsStyleName(physicsStyle) << '\n';
            }
            styleKeyHeld = styleNow;
        }

        animationTimer += dt;
        if (animationTimer >= 0.12f)
        {
            animationTimer = 0.f;
            animationFrame = (animationFrame + 1) % 3;
        }

        if (gameState == GameState::Ready)
        {
            backgroundOffset += backgroundSpeed * dt;
            if (backgroundOffset >= backgroundWidth)
            {
                backgroundOffset -= backgroundWidth;
            }

            birdXPos = birdStartX;
            birdVelocityX = 0.f;
            readyBobTime += dt;
            birdY = 220.f + std::sin(readyBobTime * 4.f) * 5.f;
            birdAngle = 0.f;
            if (flapPressed)
            {
                gameState = GameState::Running;
                birdVelocity = flapVelocity;
                wingSound.play();
                swooshSound.play();
            }
        }
        else if (gameState == GameState::Running)
        {
            birdXPos = birdStartX;
            birdVelocityX = 0.f;

            birdVelocity += gravity * dt;
            birdY += birdVelocity * dt;

            backgroundOffset += backgroundSpeed * dt;
            if (backgroundOffset >= backgroundWidth)
            {
                backgroundOffset -= backgroundWidth;
            }

            baseOffset += pipeSpeed * dt;
            const float baseWidth = static_cast<float>(baseTexture.getSize().x);
            if (baseOffset >= baseWidth)
            {
                baseOffset -= baseWidth;
            }

            pipeSpawnTimer += dt;
            if (pipeSpawnTimer >= pipeSpawnSeconds)
            {
                pipeSpawnTimer -= pipeSpawnSeconds;
                spawnPipe();
            }

            for (auto& pipe : pipes)
            {
                pipe.x -= pipeSpeed * dt;

                if (!pipe.scored && (pipe.x + pipeWidth) < birdXPos)
                {
                    pipe.scored = true;
                    ++score;
                    pointSound.play();
                }
            }

            while (!pipes.empty() && (pipes.front().x + pipeWidth) < -10.f)
            {
                pipes.erase(pipes.begin());
            }

            if (flapPressed)
            {
                birdVelocity = flapVelocity;
                wingSound.play();
            }

            if (birdVelocity < -40.f)
            {
                birdAngle = -25.f;
            }
            else if (birdVelocity > 220.f)
            {
                birdAngle = 75.f;
            }
            else if (std::fabs(birdVelocity) < 35.f)
            {
                birdAngle = 0.f;
            }
            else if (birdVelocity < 0.f)
            {
                const float t = (birdVelocity + 40.f) / 40.f;
                birdAngle = -25.f + (25.f * t);
            }
            else
            {
                const float t = birdVelocity / 220.f;
                birdAngle = 75.f * t;
            }

            Rect birdHitbox{birdXPos + 3.f, birdY + 3.f, birdWidth - 6.f, birdHeight - 6.f};
            if (birdHitbox.y <= 0.f)
            {
                triggerGameOver();
            }

            if ((birdHitbox.y + birdHitbox.h) >= groundY)
            {
                birdY = groundY - birdHeight;
                triggerGameOver();
            }

            for (const auto& pipe : pipes)
            {
                const float gapTop = pipe.gapCenterY - (pipeGapSize * 0.5f);
                const float gapBottom = pipe.gapCenterY + (pipeGapSize * 0.5f);
                Rect topRect{pipe.x, 0.f, pipeWidth, gapTop};
                Rect bottomRect{pipe.x, gapBottom, pipeWidth, groundY - gapBottom};

                if (intersects(birdHitbox, topRect) || intersects(birdHitbox, bottomRect))
                {
                    triggerGameOver();
                    break;
                }
            }
        }
        else
        {
            birdVelocity += gravity * deathGravityScale * dt;
            const float velocityDamping = std::max(0.f, 1.f - (dt * activeDeathSettings.xDamp));
            birdVelocityX *= velocityDamping;
            birdAngularVelocity *= std::max(0.f, 1.f - (dt * activeDeathSettings.spinDamp));
            birdXPos += birdVelocityX * dt;
            birdY += birdVelocity * dt;

            if (birdXPos < 0.f)
            {
                birdXPos = 0.f;
                birdVelocityX = 0.f;
            }
            else if (birdXPos > (static_cast<float>(gameWidth) - birdWidth))
            {
                birdXPos = static_cast<float>(gameWidth) - birdWidth;
                birdVelocityX = 0.f;
            }

            Rect birdHitbox{birdXPos + 3.f, birdY + 3.f, birdWidth - 6.f, birdHeight - 6.f};
            for (const auto& pipe : pipes)
            {
                const float gapTop = pipe.gapCenterY - (pipeGapSize * 0.5f);
                const float gapBottom = pipe.gapCenterY + (pipeGapSize * 0.5f);
                Rect topRect{pipe.x, 0.f, pipeWidth, gapTop};
                Rect bottomRect{pipe.x, gapBottom, pipeWidth, groundY - gapBottom};

                auto resolveCollision = [&](const Rect& obstacle)
                {
                    if (!intersects(birdHitbox, obstacle))
                    {
                        return;
                    }

                    const float overlapLeft = (birdHitbox.x + birdHitbox.w) - obstacle.x;
                    const float overlapRight = (obstacle.x + obstacle.w) - birdHitbox.x;
                    const float overlapTop = (birdHitbox.y + birdHitbox.h) - obstacle.y;
                    const float overlapBottom = (obstacle.y + obstacle.h) - birdHitbox.y;

                    const float minOverlapX = (overlapLeft < overlapRight) ? overlapLeft : overlapRight;
                    const float minOverlapY = (overlapTop < overlapBottom) ? overlapTop : overlapBottom;

                    if (minOverlapX < minOverlapY)
                    {
                        if (overlapLeft < overlapRight)
                        {
                            birdXPos -= overlapLeft;
                        }
                        else
                        {
                            birdXPos += overlapRight;
                        }
                        birdVelocityX = 0.f;
                    }
                    else
                    {
                        if (overlapTop < overlapBottom)
                        {
                            birdY -= overlapTop;
                            if (birdVelocity > 0.f)
                            {
                                birdVelocity = 0.f;
                            }
                        }
                        else
                        {
                            birdY += overlapBottom;
                            if (birdVelocity < 0.f)
                            {
                                birdVelocity = 0.f;
                            }
                        }
                    }
                };

                resolveCollision(topRect);
                birdHitbox = Rect{birdXPos + 3.f, birdY + 3.f, birdWidth - 6.f, birdHeight - 6.f};
                resolveCollision(bottomRect);
                birdHitbox = Rect{birdXPos + 3.f, birdY + 3.f, birdWidth - 6.f, birdHeight - 6.f};
            }

            const float maxBirdY = groundY - birdHeight;
            if (birdY > maxBirdY)
            {
                birdY = maxBirdY;
                birdVelocity = 0.f;
            }

            birdAngle += birdAngularVelocity * dt;

            if (queuedDieSound)
            {
                dieSound.play();
                queuedDieSound = false;
            }

            if (flapPressed)
            {
                resetGame();
                swooshSound.play();
            }
        }

        bird.setTexture(birdTextures[static_cast<std::size_t>(birdColor)][static_cast<std::size_t>(animationFrame)], true);
        bird.setOrigin({birdWidth * 0.5f, birdHeight * 0.5f});
        bird.setPosition({birdXPos + (birdWidth * 0.5f), birdY + (birdHeight * 0.5f)});
        bird.setRotation(sf::degrees(birdAngle));

        window.clear();
        backgroundDay.setPosition({-backgroundOffset, 0.f});
        window.draw(backgroundDay);
        backgroundDay.setPosition({-backgroundOffset + backgroundWidth, 0.f});
        window.draw(backgroundDay);

        backgroundNight.setPosition({-backgroundOffset, 0.f});
        window.draw(backgroundNight);
        backgroundNight.setPosition({-backgroundOffset + backgroundWidth, 0.f});
        window.draw(backgroundNight);

        for (const auto& pipe : pipes)
        {
            const float gapTop = pipe.gapCenterY - (pipeGapSize * 0.5f);
            const float gapBottom = pipe.gapCenterY + (pipeGapSize * 0.5f);

            pipeTop.setPosition({pipe.x, gapTop});
            pipeBottom.setPosition({pipe.x, gapBottom});
            window.draw(pipeTop);
            window.draw(pipeBottom);
        }

        window.draw(bird);

        const float baseWidth = static_cast<float>(baseTexture.getSize().x);
        base.setPosition({-baseOffset, groundY});
        window.draw(base);
        base.setPosition({-baseOffset + baseWidth, groundY});
        window.draw(base);

        if (gameState == GameState::Ready)
        {
            window.draw(message);
        }
        else if (gameState == GameState::GameOver)
        {
            window.draw(gameOver);
        }

        if (gameState == GameState::Running)
        {
            const std::string scoreText = std::to_string(score);
            float totalWidth = 0.f;
            for (const char c : scoreText)
            {
                totalWidth += static_cast<float>(digitTextures[static_cast<std::size_t>(c - '0')].getSize().x);
            }

            float scoreX = (static_cast<float>(gameWidth) - totalWidth) * 0.5f;
            const float scoreY = 40.f;
            for (const char c : scoreText)
            {
                sf::Sprite digitSprite(digitTextures[static_cast<std::size_t>(c - '0')]);
                digitSprite.setPosition({scoreX, scoreY});
                window.draw(digitSprite);
                scoreX += static_cast<float>(digitTextures[static_cast<std::size_t>(c - '0')].getSize().x);
            }
        }

        window.display();
    }

    return 0;
}








