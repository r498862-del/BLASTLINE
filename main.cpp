#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <mmsystem.h>
#include <gl/GL.h>
#include <gl/GLU.h>
#include <cmath>
#include <vector>
#include <queue>
#include <random>
#include <algorithm>
#include <string>
#include <cstdio>
#include <fstream>
#include <thread>
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "glu32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "winmm.lib")

constexpr int WORLD_X = 128;
constexpr int WORLD_Y = 48;
constexpr int WORLD_Z = 128;
constexpr int MAX_LEVELS = 50;
constexpr float PI = 3.14159265359f;

enum BlockType : uint8_t {
    AIR = 0, GROUND = 1, CONCRETE = 2, BRICK = 3, GLASS = 4, TNT = 5, GOLD = 6
};
struct Vec3 {
    float x, y, z;
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
};

struct Color3 {
    float r, g, b;
};

struct Vertex {
    float x, y, z;
    float u, v;
    float r, g, b;
};
struct Debris {
    Vec3 pos, vel;
    Color3 col;
    float size, life;
};

struct Grenade {
    Vec3 pos, vel;
    float fuse;
    float spin;
};

struct EnemyDrone {
    Vec3 pos, vel;
    float hp;
    float shootCooldown;
    float hoverPhase;
    float spinAngle;
    float tiltAngle;
    bool alive;
    bool dying;
    float deathTimer;
};
struct GroundNPC {
    Vec3 pos, vel;
    float yaw;
    float hp;
    float shootCooldown;
    float walkPhase;
    float recoilAnim;
    float deathTilt;
    float deathTimer;
    bool isFriendly;
    bool alive;
    bool dying;
};

struct LaserBeam {
    Vec3 start, end;
    Color3 col;
    float life;
};
enum AppScreenState { STATE_MENU = 0, STATE_SETTINGS = 1, STATE_PLAYING = 2, STATE_SHOP = 3, STATE_PAUSE = 4 };
int g_AppState = STATE_MENU;
int g_PrevState = STATE_MENU;
int g_GameMode = 1;

int g_CurrentLevel = 1;
int g_MaxUnlockedLevel = 1;
int g_Coins = 100;
int g_GrenadeAmmo = 3;
int g_RifleLevel = 1;
bool g_HasLauncher = false;
bool g_HasRailgun = false;
bool g_HasAK47 = false;
int g_ArmorTier = 0;
int g_SelectedSkin = 0;
bool g_UnlockedSkins[4] = {true, false, false, false};

int g_ShopPreviewType = 0;
float g_PreviewAngle = 0.0f;

bool g_LevelCleared = false;
float g_LevelClearTimer = 0.0f;
int g_LastRewardCoins = 0;
int g_ClipAmmo[5]    = {0, 20, 6,  5,  30};
int g_MaxClipAmmo[5] = {0, 20, 6,  5,  30};
int g_ReserveAmmo[5] = {0, 40, 18, 15, 90};
int g_MaxResAmmo[5]  = {0, 40, 18, 15, 90};

bool g_IsReloading = false;
float g_ReloadTimer = 0.0f;
float g_ReloadDuration = 1.2f;
float g_WeaponPitchKick = 0.0f;
float g_MasterVolume = 0.75f;
int g_GraphicsQuality = 2;
float g_MouseSens = 0.14f;
float g_PlayerFOV = 75.0f;

uint8_t g_World[WORLD_X][WORLD_Y][WORLD_Z];
bool g_Visited[WORLD_X][WORLD_Y][WORLD_Z];
std::vector<Vertex> g_WorldMesh;
bool g_MeshDirty = true;

std::vector<Debris> g_Debris;
std::vector<Grenade> g_Grenades;
std::vector<EnemyDrone> g_Drones;
std::vector<GroundNPC> g_NPCs;
std::vector<LaserBeam> g_Lasers;

GLuint g_AtlasTex = 0;
GLuint g_FontBase = 0;
float g_MenuCamAngle = 0.0f;
float g_MenuSlide = 0.0f;

Vec3 g_PlayerPos = {64.0f, 12.0f, 10.0f};
Vec3 g_PlayerVel = {0.0f, 0.0f, 0.0f};
float g_PlayerHP = 100.0f;
float g_PlayerMaxHP = 100.0f;
float g_PlayerArmor = 0.0f;
float g_DamageFlash = 0.0f;
int g_Kills = 0;

bool g_PlayerDying = false;
float g_PlayerDeathTimer = 0.0f;
float g_PlayerDeathRoll = 0.0f;

float g_Yaw = 0.0f;
float g_Pitch = -8.0f;
bool g_OnGround = false;
bool g_Keys[256] = {false};

int g_WeaponMode = 1;
uint8_t g_BuildMaterial = BRICK;
float g_Recoil = 0.0f;
float g_WalkBob = 0.0f;
float g_MuzzleFlash = 0.0f;
bool g_MouseLeftDown = false;
float g_AutoFireCooldown = 0.0f;
float g_TimeOfDay = 0.28f;
bool g_FastTime = false;
float g_SkyLight = 1.0f;

enum NetMode { NET_OFFLINE = 0, NET_HOST = 1, NET_CLIENT = 2 };
int g_NetMode = NET_OFFLINE;
SOCKET g_Sock = INVALID_SOCKET;
sockaddr_in g_PeerAddr = {};
bool g_PeerConnected = false;
float g_PeerTimeout = 0.0f;

Vec3 g_RemotePos = {66.0f, 12.0f, 10.0f};
float g_RemoteYaw = 0.0f;
float g_RemotePitch = 0.0f;
int g_RemoteWeapon = 1;

HWND g_Hwnd = NULL;
int g_Width = 1920, g_Height = 1080;
bool g_Running = true;

void SaveProgress() {
    std::ofstream out("save.dat");
    if (!out.is_open()) return;
    out << g_CurrentLevel << " " << g_MaxUnlockedLevel << " " << g_Coins << " "
        << g_GrenadeAmmo << " " << g_RifleLevel << " " << (g_HasLauncher ? 1 : 0) << " "
        << (g_HasRailgun ? 1 : 0) << " " << g_ArmorTier << " " << g_SelectedSkin << " "
        << (g_UnlockedSkins[1] ? 1 : 0) << " " << (g_UnlockedSkins[2] ? 1 : 0) << " "
        << (g_UnlockedSkins[3] ? 1 : 0) << " " << (g_HasAK47 ? 1 : 0) << "\n";
}

void LoadProgress() {
    std::ifstream in("save.dat");
    if (!in.is_open()) return;
    int l = 0, r = 0, s1 = 0, s2 = 0, s3 = 0, ak = 0;
    if (in >> g_CurrentLevel >> g_MaxUnlockedLevel >> g_Coins >> g_GrenadeAmmo
           >> g_RifleLevel >> l >> r >> g_ArmorTier >> g_SelectedSkin >> s1 >> s2 >> s3) {
        if (in >> ak) g_HasAK47 = (ak != 0);
        g_CurrentLevel = std::clamp(g_CurrentLevel, 1, MAX_LEVELS);
        g_MaxUnlockedLevel = std::clamp(g_MaxUnlockedLevel, 1, MAX_LEVELS);
        g_HasLauncher = (l != 0);
        g_HasRailgun = (r != 0);
        g_UnlockedSkins[1] = (s1 != 0);
        g_UnlockedSkins[2] = (s2 != 0);
        g_UnlockedSkins[3] = (s3 != 0);
    }
}
#pragma pack(push, 1)
struct NetPacket {
    uint8_t type;
    float x, y, z;
    float yaw, pitch;
    float param;
    uint8_t blockOrWeapon;
};
#pragma pack(pop)

void SendNetPacket(const NetPacket& pkt) {
    if (g_NetMode == NET_OFFLINE || g_Sock == INVALID_SOCKET) return;
    if (g_NetMode == NET_CLIENT || (g_NetMode == NET_HOST && g_PeerConnected)) {
        sendto(g_Sock, (const char*)&pkt, sizeof(pkt), 0, (sockaddr*)&g_PeerAddr, sizeof(g_PeerAddr));
    }
}
enum SoundType {
    SND_PISTOL, SND_AK47, SND_GRENADE, SND_RAILGUN,
    SND_EXPLOSION, SND_BUILD, SND_HIT, SND_EMPTY, SND_CLICK,
    SND_RELOAD_PISTOL, SND_RELOAD_AK47, SND_RELOAD_M32, SND_RELOAD_RAILGUN
};

void PlayWavChannel(const char* path) {
    static int s_Channel = 0;
    int ch = (s_Channel++) % 32;
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "close ch_%d", ch);
    mciSendStringA(cmd, NULL, 0, NULL);
    snprintf(cmd, sizeof(cmd), "open \"%s\" type waveaudio alias ch_%d", path, ch);
    if (mciSendStringA(cmd, NULL, 0, NULL) == 0) {
        snprintf(cmd, sizeof(cmd), "play ch_%d", ch);
        mciSendStringA(cmd, NULL, 0, NULL);
    }
}

void PlaySynthSound(SoundType type, bool forceUI = false) {
    if (g_AppState != STATE_PLAYING && !forceUI) return;

    float vol = g_MasterVolume;
    if (0.01f >= vol) return;

    const char* wavPath = nullptr;
    if (type == SND_PISTOL) wavPath = "sounds\\pistol.wav";
    else if (type == SND_AK47) wavPath = "sounds\\ak47.wav";
    else if (type == SND_GRENADE) wavPath = "sounds\\grenade.wav";
    else if (type == SND_RAILGUN) wavPath = "sounds\\railgun.wav";
    else if (type == SND_EXPLOSION) wavPath = "sounds\\explosion.wav";
    else if (type == SND_BUILD) wavPath = "sounds\\build.wav";
    else if (type == SND_HIT) wavPath = "sounds\\hit.wav";
    else if (type == SND_EMPTY) wavPath = "sounds\\empty.wav";
    else if (type == SND_CLICK) wavPath = "sounds\\click.wav";
    else if (type == SND_RELOAD_PISTOL) wavPath = "sounds\\reload_pistol.wav";
    else if (type == SND_RELOAD_AK47) wavPath = "sounds\\reload_ak47.wav";
    else if (type == SND_RELOAD_M32) wavPath = "sounds\\reload_m32.wav";
    else if (type == SND_RELOAD_RAILGUN) wavPath = "sounds\\reload_railgun.wav";

    if (wavPath && GetFileAttributesA(wavPath) != INVALID_FILE_ATTRIBUTES) {
        PlayWavChannel(wavPath);
        return;
    }

    bool isReload = (type == SND_RELOAD_PISTOL || type == SND_RELOAD_AK47 || type == SND_RELOAD_M32 || type == SND_RELOAD_RAILGUN);
    if (isReload && GetFileAttributesA("sounds\\reload.wav") != INVALID_FILE_ATTRIBUTES) {
        PlayWavChannel("sounds\\reload.wav");
        return;
    }

    std::thread([type, vol, isReload]() {
        const int sampleRate = 22050;
        float duration = 0.20f;
        if (type == SND_EXPLOSION) duration = 0.72f;
        else if (type == SND_RAILGUN) duration = 0.44f;
        else if (type == SND_AK47) duration = 0.16f;
        else if (type == SND_PISTOL) duration = 0.14f;
        else if (isReload) duration = 0.36f;
        else if (type == SND_EMPTY || type == SND_CLICK) duration = 0.06f;
        else if (type == SND_BUILD) duration = 0.09f;
        else if (type == SND_HIT) duration = 0.12f;

        int numSamples = (int)(sampleRate * duration);
        std::vector<int16_t> buffer(numSamples);
        std::mt19937 rng((unsigned int)GetTickCount());
        std::uniform_real_distribution<float> noise(-1.0f, 1.0f);

        float phase = 0.0f;
        for (int i = 0; numSamples > i; ++i) {
            float t = (float)i / sampleRate;
            float prog = (float)i / numSamples;
            float env = std::pow(1.0f - prog, 1.8f);
            float sample = 0.0f;

            if (type == SND_PISTOL) {
                float freq = 340.0f * std::exp(-t * 42.0f) + 75.0f;
                phase += 2.0f * PI * freq / sampleRate;
                sample = (std::sin(phase) * 0.55f + noise(rng) * 0.45f) * std::pow(1.0f - prog, 2.4f);
            } else if (type == SND_AK47) {
                float freq = 145.0f * std::exp(-t * 26.0f) + 42.0f;
                phase += 2.0f * PI * freq / sampleRate;
                sample = (std::sin(phase) * 0.65f + noise(rng) * 0.45f) * env;
            } else if (type == SND_GRENADE) {
                float freq = 95.0f * std::exp(-t * 13.0f) + 32.0f;
                phase += 2.0f * PI * freq / sampleRate;
                sample = (std::sin(phase) * 0.85f + noise(rng) * 0.25f) * env;
            } else if (type == SND_RAILGUN) {
                float freq = 1050.0f * std::exp(-t * 8.5f) + 130.0f;
                phase += 2.0f * PI * freq / sampleRate;
                sample = (std::sin(phase) * 0.5f + std::sin(phase * 2.5f) * 0.35f + noise(rng) * 0.2f) * env;
            } else if (type == SND_EXPLOSION) {
                float freq = 65.0f * std::exp(-t * 4.5f) + 22.0f;
                phase += 2.0f * PI * freq / sampleRate;
                float rumble = std::sin(phase) * 0.55f + noise(rng) * 0.65f;
                sample = std::clamp(rumble, -1.0f, 1.0f) * std::pow(1.0f - prog, 1.3f);
            } else if (isReload) {
                bool click1 = (0.06f > t);
                bool click2 = (t > 0.20f && 0.28f > t);
                float f = click1 ? 520.0f : (click2 ? 780.0f : 0.0f);
                phase += 2.0f * PI * f / sampleRate;
                sample = (f > 0.0f) ? (std::sin(phase) * 0.45f + noise(rng) * 0.35f) : 0.0f;
            } else if (type == SND_EMPTY || type == SND_CLICK) {
                phase += 2.0f * PI * 900.0f / sampleRate;
                sample = std::sin(phase) * 0.35f * env;
            } else if (type == SND_BUILD) {
                phase += 2.0f * PI * 340.0f / sampleRate;
                sample = std::sin(phase) * 0.4f * env;
            } else if (type == SND_HIT) {
                phase += 2.0f * PI * 140.0f / sampleRate;
                sample = (std::sin(phase) * 0.5f + noise(rng) * 0.5f) * env;
            }
            buffer[i] = (int16_t)(std::clamp(sample * vol, -1.0f, 1.0f) * 24000.0f);
        }

        std::vector<uint8_t> wav(44 + numSamples * 2);
        uint32_t dataSize = numSamples * 2;
        uint32_t fileSize = 36 + dataSize;
        memcpy(&wav[0], "RIFF", 4);
        memcpy(&wav[4], &fileSize, 4);
        memcpy(&wav[8], "WAVEfmt ", 8);
        uint32_t fmtSize = 16;
        uint16_t audioFmt = 1, numCh = 1, blockAlign = 2, bitsPerSample = 16;
        uint32_t byteRate = sampleRate * 2;
        memcpy(&wav[16], &fmtSize, 4);
        memcpy(&wav[20], &audioFmt, 2);
        memcpy(&wav[22], &numCh, 2);
        memcpy(&wav[24], &sampleRate, 4);
        memcpy(&wav[28], &byteRate, 4);
        memcpy(&wav[32], &blockAlign, 2);
        memcpy(&wav[34], &bitsPerSample, 2);
        memcpy(&wav[36], "data", 4);
        memcpy(&wav[40], &dataSize, 4);
        memcpy(&wav[44], buffer.data(), dataSize);

        static int s_SynthSlot = 0;
        int slot = (s_SynthSlot++) % 16;
        char tempFile[64];
        snprintf(tempFile, sizeof(tempFile), "tmp_snd_%d.wav", slot);
        std::ofstream f(tempFile, std::ios::binary);
        if (f.is_open()) {
            f.write((const char*)wav.data(), wav.size());
            f.close();
            PlayWavChannel(tempFile);
        }
    }).detach();
}

void GenerateTextureAtlas() {
    const int W = 512, H = 64, TILE = 64;
    std::vector<uint8_t> pixels(W * H * 3, 0);

    auto setPx = [&](int tx, int px, int py, uint8_t r, uint8_t g, uint8_t b) {
        int idx = ((py * W) + (tx * TILE + px)) * 3;
        pixels[idx] = r; pixels[idx + 1] = g; pixels[idx + 2] = b;
    };

    for (int y = 0; TILE > y; ++y) {
        for (int x = 0; TILE > x; ++x) {
            uint32_t hash = (((uint32_t)x * 374761393u + (uint32_t)y * 668265263u) ^ ((uint32_t)x * (uint32_t)y)) & 31u;
            int n = (int)hash - 16;

            bool gridLine = (x == 0 || y == 0 || x == 63 || y == 63);
            if (gridLine) setPx(1, x, y, 45, 75, 105);
            else setPx(1, x, y, std::clamp(28 + n / 2, 10, 60), std::clamp(38 + n / 2, 15, 70), std::clamp(52 + n / 2, 20, 90));

            bool seam = (x == 0 || y == 0 || x == 32 || y == 32);
            bool rivet = ((x == 4 || x == 28 || x == 36 || x == 60) && (y == 4 || y == 28 || y == 36 || y == 60));
            int cBase = seam ? 95 : (rivet ? 185 : 138 + n);
            setPx(2, x, y, std::clamp(cBase, 40, 220), std::clamp(cBase + 5, 45, 225), std::clamp(cBase + 14, 50, 235));

            int row = y / 16;
            int bx = (x + (row % 2) * 16) % 32;
            int by = y % 16;
            if (bx == 0 || by == 0) setPx(3, x, y, 165, 160, 155);
            else setPx(3, x, y, std::clamp(185 + n, 90, 230), std::clamp(68 + n / 2, 30, 110), std::clamp(48 + n / 2, 20, 85));
            bool frame = (3 > x || x > 60 || 3 > y || y > 60);
            bool glint = (3 > std::abs((x - y) - 12) || 2 > std::abs((x - y) + 18));
            if (frame) setPx(4, x, y, 45, 70, 90);
            else if (glint) setPx(4, x, y, 210, 245, 255);
            else setPx(4, x, y, 85 + n / 3, 185 + n / 3, 235);

            bool stripe = (12 > y || y > 51) && (((x + y) / 8) % 2 == 0);
            if (12 > y || y > 51) {
                if (stripe) setPx(5, x, y, 240, 190, 20);
                else setPx(5, x, y, 25, 25, 25);
            } else {
                setPx(5, x, y, std::clamp(225 + n, 140, 255), 35, 35);
            }

            bool gBorder = (4 > x || x > 59 || 4 > y || y > 59);
            if (gBorder) setPx(6, x, y, 190, 140, 15);
            else setPx(6, x, y, 250, std::clamp(205 + n, 150, 250), std::clamp(40 + n, 10, 110));
        }
    }

    glGenTextures(1, &g_AtlasTex);
    glBindTexture(GL_TEXTURE_2D, g_AtlasTex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, W, H, 0, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
}
void InitHUDFont(HDC hdc) {
    g_FontBase = glGenLists(96);
    HFONT hFont = CreateFontA(-18, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, ANSI_CHARSET,
        OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, FF_DONTCARE | DEFAULT_PITCH, "Consolas");
    SelectObject(hdc, hFont);
    wglUseFontBitmapsA(hdc, 32, 96, g_FontBase);
    DeleteObject(hFont);
}

void DrawHUDText(float x, float y, const char* text, Color3 col) {
    glColor3f(col.r, col.g, col.b);
    glRasterPos2f(x, y);
    glPushAttrib(GL_LIST_BIT);
    glListBase(g_FontBase - 32);
    glCallLists((GLsizei)strlen(text), GL_UNSIGNED_BYTE, text);
    glPopAttrib();
}
const char* GetMaterialName(uint8_t t) {
    switch (t) {
        case CONCRETE: return "CONCRETE"; case BRICK: return "BRICK";
        case GLASS: return "GLASS"; case TNT: return "TNT"; case GOLD: return "GOLD";
        default: return "BLOCK";
    }
}

const char* GetWeaponName(int m) {
    switch (m) {
        case 1: return "[1] TACTICAL PISTOL";
        case 2: return "[2] M32 LAUNCHER";
        case 3: return "[3] RAILGUN PIERCER";
        case 4: return "[4] KALASHNIKOV AK-47";
        default: return "WEAPON";
    }
}

const char* GetSkinName(int s) {
    switch (s) {
        case 0: return "STANDARD STEEL";
        case 1: return "CRIMSON FURY";
        case 2: return "CYBER NEON";
        case 3: return "ROYAL GOLD";
        default: return "STEEL";
    }
}

Color3 GetWeaponSkinColor(int skinId) {
    switch (skinId) {
        case 1: return {0.82f, 0.14f, 0.18f};
        case 2: return {0.08f, 0.85f, 0.95f};
        case 3: return {0.96f, 0.76f, 0.14f};
        default: return {0.26f, 0.30f, 0.38f};
    }
}

const char* GetQualityName(int q) {
    if (q == 0) return "LOW (FAST)";
    if (q == 1) return "MEDIUM (BALANCED)";
    return "ULTRA (MAX RANGE & DEBRIS)";
}
Color3 GetDebrisColor(uint8_t type) {
    switch (type) {
        case GROUND:   return {0.16f, 0.22f, 0.30f};
        case CONCRETE: return {0.56f, 0.60f, 0.66f};
        case BRICK:    return {0.75f, 0.28f, 0.20f};
        case GLASS:    return {0.45f, 0.85f, 0.98f};
        case TNT:      return {0.95f, 0.16f, 0.16f};
        case GOLD:     return {0.98f, 0.80f, 0.15f};
        default:       return {0.6f, 0.6f, 0.6f};
    }
}

inline bool InBounds(int x, int y, int z) {
    return x >= 0 && WORLD_X > x && y >= 0 && WORLD_Y > y && z >= 0 && WORLD_Z > z;
}

inline uint8_t GetVoxel(int x, int y, int z) {
    return InBounds(x, y, z) ? g_World[x][y][z] : AIR;
}
void CheckStructuralIntegrity() {
    memset(g_Visited, 0, sizeof(g_Visited));
    std::queue<int> q;

    for (int x = 0; WORLD_X > x; ++x) {
        for (int z = 0; WORLD_Z > z; ++z) {
            if (g_World[x][0][z] != AIR) {
                g_Visited[x][0][z] = true;
                q.push((x << 16) | (0 << 8) | z);
            }
        }
    }

    static const int dirs[6][3] = {{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
    while (!q.empty()) {
        int code = q.front(); q.pop();
        int x = (code >> 16) & 0xFF;
        int y = (code >> 8) & 0xFF;
        int z = code & 0xFF;

        for (int d = 0; 6 > d; ++d) {
            int nx = x + dirs[d][0], ny = y + dirs[d][1], nz = z + dirs[d][2];
            if (InBounds(nx, ny, nz) && !g_Visited[nx][ny][nz] && g_World[nx][ny][nz] != AIR) {
                g_Visited[nx][ny][nz] = true;
                q.push((nx << 16) | (ny << 8) | nz);
            }
        }
    }
    static std::mt19937 rng(42);
    std::uniform_real_distribution<float> drift(-2.2f, 2.2f);
    size_t maxDebris = (g_GraphicsQuality == 0) ? 200 : ((g_GraphicsQuality == 1) ? 550 : 1100);

    for (int x = 0; WORLD_X > x; ++x) {
        for (int y = 1; WORLD_Y > y; ++y) {
            for (int z = 0; WORLD_Z > z; ++z) {
                uint8_t t = g_World[x][y][z];
                if (t != AIR && !g_Visited[x][y][z]) {
                    if (maxDebris > g_Debris.size()) {
                        g_Debris.push_back({
                            {x + 0.5f, y + 0.5f, z + 0.5f},
                            {drift(rng), -1.8f, drift(rng)},
                            GetDebrisColor(t), 0.72f, 2.6f
                        });
                    }
                    g_World[x][y][z] = AIR;
                    g_MeshDirty = true;
                }
            }
        }
    }
}
void RefillAllAmmo() {
    for (int w = 1; 4 >= w; ++w) {
        g_ClipAmmo[w] = g_MaxClipAmmo[w];
        g_ReserveAmmo[w] = g_MaxResAmmo[w];
    }
    g_IsReloading = false;
    g_ReloadTimer = 0.0f;
}

void SpawnLevelWave(int droneCount, int enemyNpcCount, int levelNum) {
    static std::mt19937 rng((unsigned int)GetTickCount() + levelNum * 17);
    std::uniform_real_distribution<float> distPos(20.0f, 108.0f);
    std::uniform_real_distribution<float> distH(15.0f, 26.0f);
    std::uniform_real_distribution<float> distPhase(0.0f, 6.28f);

    float enemyHP = 85.0f + (levelNum - 1) * 5.0f;
    float droneHP = 95.0f + (levelNum - 1) * 6.0f;

    for (int i = 0; droneCount > i; ++i) {
        g_Drones.push_back({
            {distPos(rng), distH(rng), distPos(rng)},
            {0.0f, 0.0f, 0.0f},
            droneHP, 1.4f + (i * 0.25f), distPhase(rng), 0.0f, 0.0f,
            true, false, 0.0f
        });
    }

    for (int i = 0; enemyNpcCount > i; ++i) {
        g_NPCs.push_back({
            {distPos(rng), 3.0f, distPos(rng)},
            {0.0f, 0.0f, 0.0f},
            distPhase(rng) * 57.0f,
            enemyHP, 1.1f + (i * 0.15f), distPhase(rng), 0.0f, 0.0f, 0.0f,
            false, true, false
        });
    }
}
void BuildHouse(int sx, int sz, int w, int d, int h, int levelNum) {
    int wearChance = std::min(32, (levelNum - 1) * 2 / 3);
    for (int y = 1; h >= y; ++y) {
        for (int x = sx; sx + w > x; ++x) {
            for (int z = sz; sz + d > z; ++z) {
                if (!InBounds(x, y, z)) continue;
                bool edge = (x == sx || x == sx + w - 1 || z == sz || z == sz + d - 1);
                if (!edge && h > y) continue;
                if (z == sz && x == sx + w / 2 && 2 >= y) continue;

                uint32_t holeHash = ((uint32_t)x * 73u + (uint32_t)y * 19u + (uint32_t)z * 43u + (uint32_t)levelNum * 11u) % 100u;
                if (y > 1 && wearChance > (int)holeHash) continue;

                if (y % 4 == 3 && h > y && (x == sx + 2 || x == sx + w - 3 || z == sz + 2 || z == sz + d - 3))
                    g_World[x][y][z] = GLASS;
                else if (y == h || y == 1)
                    g_World[x][y][z] = (levelNum > 25) ? BRICK : CONCRETE;
                else
                    g_World[x][y][z] = (levelNum > 35) ? GLASS : BRICK;
            }
        }
    }
    if (InBounds(sx + 2, 1, sz + 2)) g_World[sx + 2][1][sz + 2] = TNT;
    if (InBounds(sx + w / 2, 1, sz + d / 2)) g_World[sx + w / 2][1][sz + d / 2] = GOLD;
}

void BuildSkyscraper(int cx, int cz, int rad, int h, int levelNum) {
    int actualH = std::max(12, h - (levelNum - 1) / 3);
    for (int y = 1; actualH >= y; ++y) {
        for (int dx = -rad; rad >= dx; ++dx) {
            for (int dz = -rad; rad >= dz; ++dz) {
                int x = cx + dx, z = cz + dz;
                if (!InBounds(x, y, z)) continue;
                bool wall = (std::abs(dx) == rad || std::abs(dz) == rad);
                if (!wall && actualH > y) {
                    if (dx == 0 && dz == 0 && y % 6 == 0) g_World[x][y][z] = TNT;
                    continue;
                }
                bool isCorner = (std::abs(dx) == rad && std::abs(dz) == rad);
                if (isCorner || y % 4 == 0 || y == actualH) g_World[x][y][z] = (levelNum > 30) ? BRICK : CONCRETE;
                else g_World[x][y][z] = GLASS;
            }
        }
    }
}
void BuildBridge(int sx, int sz, int len, int height) {
    for (int i = 0; len > i; ++i) {
        for (int dz = 0; 4 > dz; ++dz) {
            if (InBounds(sx + i, height, sz + dz)) g_World[sx + i][height][sz + dz] = CONCRETE;
            if ((dz == 0 || dz == 3) && InBounds(sx + i, height + 1, sz + dz)) g_World[sx + i][height + 1][sz + dz] = GLASS;
        }
        if (i == 0 || i == len - 1 || i == len / 2) {
            for (int y = 1; height > y; ++y) {
                if (InBounds(sx + i, y, sz)) g_World[sx + i][y][sz] = CONCRETE;
                if (InBounds(sx + i, y, sz + 3)) g_World[sx + i][y][sz + 3] = CONCRETE;
            }
        }
    }
}

void GenerateMegacityLevel(int levelNum) {
    memset(g_World, AIR, sizeof(g_World));
    g_Drones.clear();
    g_NPCs.clear();
    g_Lasers.clear();
    g_Grenades.clear();
    g_Debris.clear();
    g_LevelCleared = false;
    g_LevelClearTimer = 0.0f;

    g_PlayerMaxHP = std::max(45.0f, 100.0f - (float)(levelNum - 1) * 1.1f);
    g_PlayerHP = g_PlayerMaxHP;
    g_PlayerArmor = (g_ArmorTier == 1) ? 50.0f : ((g_ArmorTier == 2) ? 100.0f : 0.0f);
    g_PlayerPos = {64.0f, 12.0f, 10.0f};
    g_PlayerDying = false;
    RefillAllAmmo();

    for (int x = 0; WORLD_X > x; ++x)
        for (int z = 0; WORLD_Z > z; ++z)
            g_World[x][0][z] = GROUND;

    int shift = (levelNum * 3) % 10;
    BuildHouse(18 + shift, 26, 12, 12, 8, levelNum);
    BuildHouse(48, 24 + shift / 2, 14, 10, 9, levelNum);
    BuildHouse(82 - shift, 26, 12, 12, 7, levelNum);
    BuildHouse(22, 86 - shift / 2, 14, 12, 9, levelNum);
    BuildHouse(84, 84, 13, 13, 8, levelNum);

    BuildSkyscraper(42, 62, 4, 34, levelNum);
    BuildSkyscraper(84, 62, 4, 30, levelNum);
    BuildSkyscraper(64, 96, 5, 38, levelNum);
    BuildSkyscraper(64, 42, 3, 24, levelNum);

    BuildBridge(47, 60, 33, 14);
    BuildBridge(28, 38, 12, 6);

    int droneCount = 2 + (levelNum - 1) / 3;
    int enemyCount = 8 + (levelNum - 1) / 2;
    SpawnLevelWave(droneCount, enemyCount, levelNum);

    CheckStructuralIntegrity();
    g_MeshDirty = true;
}
void GenerateSandbox() {
    memset(g_World, AIR, sizeof(g_World));
    g_Drones.clear();
    g_NPCs.clear();
    g_Lasers.clear();
    g_Grenades.clear();
    g_Debris.clear();
    g_LevelCleared = false;
    g_PlayerMaxHP = 100.0f;
    g_PlayerHP = 100.0f;
    g_PlayerArmor = (g_ArmorTier == 1) ? 50.0f : ((g_ArmorTier == 2) ? 100.0f : 0.0f);
    g_PlayerPos = {64.0f, 12.0f, 10.0f};
    g_PlayerDying = false;
    RefillAllAmmo();

    for (int x = 0; WORLD_X > x; ++x)
        for (int z = 0; WORLD_Z > z; ++z)
            g_World[x][0][z] = GROUND;

    g_MeshDirty = true;
}

void LoadCurrentModeWorld() {
    if (g_GameMode == 1) GenerateMegacityLevel(g_CurrentLevel);
    else GenerateSandbox();
}
void RebuildWorldMesh() {
    g_WorldMesh.clear();
    g_WorldMesh.reserve(450000);

    struct FaceDef {
        int nx, ny, nz;
        float shade;
        float v[4][3];
        float uv[4][2];
    };
    static const FaceDef faces[6] = {
        { 0,  1,  0, 1.00f, {{0,1,0}, {0,1,1}, {1,1,1}, {1,1,0}}, {{0,0},{0,1},{1,1},{1,0}}},
        { 0, -1,  0, 0.45f, {{0,0,0}, {1,0,0}, {1,0,1}, {0,0,1}}, {{0,0},{1,0},{1,1},{0,1}}},
        { 1,  0,  0, 0.82f, {{1,0,0}, {1,1,0}, {1,1,1}, {1,0,1}}, {{0,1},{0,0},{1,0},{1,1}}},
        {-1,  0,  0, 0.68f, {{0,0,1}, {0,1,1}, {0,1,0}, {0,0,0}}, {{0,1},{0,0},{1,0},{1,1}}},
        { 0,  0,  1, 0.90f, {{1,0,1}, {1,1,1}, {0,1,1}, {0,0,1}}, {{0,1},{0,0},{1,0},{1,1}}},
        { 0,  0, -1, 0.60f, {{0,0,0}, {0,1,0}, {1,1,0}, {1,0,0}}, {{0,1},{0,0},{1,0},{1,1}}}
    };
    const float tileW = 1.0f / 8.0f;
    const float eps = 0.001f;

    for (int x = 0; WORLD_X > x; ++x) {
        for (int y = 0; WORLD_Y > y; ++y) {
            for (int z = 0; WORLD_Z > z; ++z) {
                uint8_t t = g_World[x][y][z];
                if (t == AIR) continue;
                float u0 = t * tileW + eps;
                float u1 = (t + 1) * tileW - eps;

                for (int f = 0; 6 > f; ++f) {
                    if (GetVoxel(x + faces[f].nx, y + faces[f].ny, z + faces[f].nz) != AIR) continue;
                    float sh = faces[f].shade;
                    for (int k = 0; 4 > k; ++k) {
                        float u = (faces[f].uv[k][0] > 0.5f) ? u1 : u0;
                        float v = (faces[f].uv[k][1] > 0.5f) ? (1.0f - eps) : eps;
                        g_WorldMesh.push_back({
                            x + faces[f].v[k][0],
                            y + faces[f].v[k][1],
                            z + faces[f].v[k][2],
                            u, v, sh, sh, sh
                        });
                    }
                }
            }
        }
    }
    g_MeshDirty = false;
}
void ExplodeInternal(Vec3 center, float radius) {
    static std::mt19937 rng(1337);
    std::uniform_real_distribution<float> distVel(-8.5f, 8.5f);
    std::uniform_real_distribution<float> distUp(4.5f, 13.0f);
    size_t maxDebris = (g_GraphicsQuality == 0) ? 200 : ((g_GraphicsQuality == 1) ? 550 : 1100);

    int minX = std::max(0, (int)std::floor(center.x - radius));
    int maxX = std::min(WORLD_X - 1, (int)std::ceil(center.x + radius));
    int minY = std::max(1, (int)std::floor(center.y - radius));
    int maxY = std::min(WORLD_Y - 1, (int)std::ceil(center.y + radius));
    int minZ = std::max(0, (int)std::floor(center.z - radius));
    int maxZ = std::min(WORLD_Z - 1, (int)std::ceil(center.z + radius));

    std::vector<Vec3> chainTnt;

    for (int x = minX; maxX >= x; ++x) {
        for (int y = minY; maxY >= y; ++y) {
            for (int z = minZ; maxZ >= z; ++z) {
                uint8_t t = g_World[x][y][z];
                if (t == AIR) continue;
                float dx = (x + 0.5f) - center.x;
                float dy = (y + 0.5f) - center.y;
                float dz = (z + 0.5f) - center.z;
                if (radius * radius >= dx * dx + dy * dy + dz * dz) {
                    if (t == TNT) chainTnt.push_back({(float)x + 0.5f, (float)y + 0.5f, (float)z + 0.5f});
                    if (maxDebris > g_Debris.size()) {
                        g_Debris.push_back({
                            {x + 0.5f, y + 0.5f, z + 0.5f},
                            {distVel(rng) + dx * 2.5f, distUp(rng) + dy * 1.6f, distVel(rng) + dz * 2.5f},
                            GetDebrisColor(t), 0.34f, 1.9f
                        });
                    }
                    g_World[x][y][z] = AIR;
                    g_MeshDirty = true;
                }
            }
        }
    }
    for (auto& d : g_Drones) {
        if (!d.alive || d.dying) continue;
        Vec3 diff = d.pos - center;
        float dist = std::sqrt(diff.x * diff.x + diff.y * diff.y + diff.z * diff.z);
        if ((radius + 2.4f) >= dist) {
            d.hp -= 130.0f;
            if (0.0f >= d.hp) {
                d.dying = true;
                d.deathTimer = 2.6f;
                d.vel = {distVel(rng) * 0.4f, 3.0f, distVel(rng) * 0.4f};
                if (g_AppState == STATE_PLAYING) g_Kills++;
            }
        }
    }

    for (auto& n : g_NPCs) {
        if (!n.alive || n.dying) continue;
        Vec3 diff = n.pos - center;
        float dist = std::sqrt(diff.x * diff.x + diff.y * diff.y + diff.z * diff.z);
        if ((radius + 2.2f) >= dist) {
            n.hp -= 130.0f;
            if (0.0f >= n.hp) {
                n.dying = true;
                n.deathTimer = 4.5f;
                if (g_AppState == STATE_PLAYING && !n.isFriendly) g_Kills++;
            }
        }
    }

    for (const auto& tntPos : chainTnt) {
        ExplodeInternal(tntPos, 5.2f);
    }
}

void ExplodeAt(Vec3 center, float radius, bool fromNet = false) {
    PlaySynthSound(SND_EXPLOSION);
    ExplodeInternal(center, radius);
    CheckStructuralIntegrity();
    if (!fromNet) {
        SendNetPacket({2, center.x, center.y, center.z, 0, 0, radius, 0});
    }
}

struct RayHit {
    bool hit = false;
    int x = 0, y = 0, z = 0;
    int nx = 0, ny = 0, nz = 0;
    float dist = 0.0f;
};

RayHit CastVoxelRay(Vec3 origin, Vec3 dir, float maxDist) {
    RayHit res;
    int x = (int)std::floor(origin.x);
    int y = (int)std::floor(origin.y);
    int z = (int)std::floor(origin.z);

    int stepX = (dir.x > 0) ? 1 : -1;
    int stepY = (dir.y > 0) ? 1 : -1;
    int stepZ = (dir.z > 0) ? 1 : -1;

    float tDeltaX = (dir.x != 0.0f) ? std::abs(1.0f / dir.x) : 1e30f;
    float tDeltaY = (dir.y != 0.0f) ? std::abs(1.0f / dir.y) : 1e30f;
    float tDeltaZ = (dir.z != 0.0f) ? std::abs(1.0f / dir.z) : 1e30f;

    float tMaxX = (dir.x > 0) ? (x + 1.0f - origin.x) * tDeltaX : (origin.x - x) * tDeltaX;
    float tMaxY = (dir.y > 0) ? (y + 1.0f - origin.y) * tDeltaY : (origin.y - y) * tDeltaY;
    float tMaxZ = (dir.z > 0) ? (z + 1.0f - origin.z) * tDeltaZ : (origin.z - z) * tDeltaZ;
    float dist = 0.0f;
    while (maxDist >= dist) {
        if (GetVoxel(x, y, z) != AIR) {
            res.hit = true;
            res.x = x; res.y = y; res.z = z;
            res.dist = dist;
            return res;
        }
        if (tMaxY > tMaxX) {
            if (tMaxZ > tMaxX) {
                dist = tMaxX; x += stepX; tMaxX += tDeltaX;
                res.nx = -stepX; res.ny = 0; res.nz = 0;
            } else {
                dist = tMaxZ; z += stepZ; tMaxZ += tDeltaZ;
                res.nx = 0; res.ny = 0; res.nz = -stepZ;
            }
        } else {
            if (tMaxZ > tMaxY) {
                dist = tMaxY; y += stepY; tMaxY += tDeltaY;
                res.nx = 0; res.ny = -stepY; res.nz = 0;
            } else {
                dist = tMaxZ; z += stepZ; tMaxZ += tDeltaZ;
                res.nx = 0; res.ny = 0; res.nz = -stepZ;
            }
        }
    }
    return res;
}

Vec3 GetForwardVector() {
    float radYaw = g_Yaw * PI / 180.0f;
    float radPitch = g_Pitch * PI / 180.0f;
    return {
        std::sin(radYaw) * std::cos(radPitch),
        std::sin(radPitch),
        std::cos(radYaw) * std::cos(radPitch)
    };
}
void SpawnStructureAtLook(int presetId) {
    Vec3 eye = {g_PlayerPos.x, g_PlayerPos.y + 1.62f, g_PlayerPos.z};
    Vec3 dir = GetForwardVector();
    RayHit hit = CastVoxelRay(eye, dir, 75.0f);

    int tx = hit.hit ? hit.x : (int)std::floor(eye.x + dir.x * 16.0f);
    int ty = hit.hit ? (hit.y + 1) : 1;
    int tz = hit.hit ? hit.z : (int)std::floor(eye.z + dir.z * 16.0f);

    tx = std::clamp(tx, 6, WORLD_X - 18);
    tz = std::clamp(tz, 6, WORLD_Z - 18);
    ty = std::max(1, ty);

    if (presetId == 1) BuildHouse(tx, tz, 10, 10, 7, 1);
    else if (presetId == 2) BuildSkyscraper(tx, tz, 4, 28, 1);
    else if (presetId == 3) BuildBridge(tx, tz, 18, ty + 6);
    else if (presetId == 4) {
        for (int dy = 0; 3 > dy; ++dy)
            for (int dx = 0; (3 - dy) > dx; ++dx)
                for (int dz = 0; (3 - dy) > dz; ++dz)
                    if (InBounds(tx + dx, ty + dy, tz + dz))
                        g_World[tx + dx][ty + dy][tz + dz] = TNT;
    } else if (presetId == 5) {
        g_Drones.push_back({{(float)tx, (float)(ty + 8), (float)tz}, {0, 0, 0}, 100.0f, 1.2f, 0.0f, 0.0f, 0.0f, true, false, 0.0f});
    } else if (presetId == 6) {
        g_NPCs.push_back({{(float)tx, (float)(ty + 1), (float)tz}, {0, 0, 0}, 0.0f, 100.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, true, false});
    }
    PlaySynthSound(SND_BUILD);
    g_MeshDirty = true;
}
void StartReload() {
    if (g_IsReloading || g_PlayerDying) return;
    int w = g_WeaponMode;
    if (g_ClipAmmo[w] >= g_MaxClipAmmo[w]) return;
    if (0 >= g_ReserveAmmo[w] && g_GameMode == 1) {
        PlaySynthSound(SND_EMPTY);
        return;
    }

    g_IsReloading = true;
    if (w == 1) {
        g_ReloadDuration = 1.1f;
        PlaySynthSound(SND_RELOAD_PISTOL);
    } else if (w == 2) {
        g_ReloadDuration = 1.6f;
        PlaySynthSound(SND_RELOAD_M32);
    } else if (w == 3) {
        g_ReloadDuration = 1.8f;
        PlaySynthSound(SND_RELOAD_RAILGUN);
    } else if (w == 4) {
        g_ReloadDuration = 1.4f;
        PlaySynthSound(SND_RELOAD_AK47);
    }
    g_ReloadTimer = g_ReloadDuration;
}

void FinishReload() {
    int w = g_WeaponMode;
    int needed = g_MaxClipAmmo[w] - g_ClipAmmo[w];
    if (g_GameMode == 2) {
        g_ClipAmmo[w] = g_MaxClipAmmo[w];
    } else {
        int take = std::min(needed, g_ReserveAmmo[w]);
        g_ClipAmmo[w] += take;
        g_ReserveAmmo[w] -= take;
    }
    g_IsReloading = false;
    g_ReloadTimer = 0.0f;
}
void ThrowHandGrenade() {
    if (0 >= g_GrenadeAmmo && g_GameMode == 1) {
        PlaySynthSound(SND_EMPTY);
        return;
    }
    if (g_GameMode == 1) {
        g_GrenadeAmmo--;
        SaveProgress();
    }
    Vec3 eye = {g_PlayerPos.x, g_PlayerPos.y + 1.62f, g_PlayerPos.z};
    Vec3 dir = GetForwardVector();
    PlaySynthSound(SND_GRENADE);
    g_Grenades.push_back({
        eye + dir * 0.9f,
        {dir.x * 24.0f, dir.y * 24.0f + 5.2f, dir.z * 24.0f},
        2.3f, 0.0f
    });
}

void FireWeapon() {
    if (g_IsReloading) return;
    int w = g_WeaponMode;

    if (w == 2 && !g_HasLauncher && g_GameMode == 1) { PlaySynthSound(SND_EMPTY); return; }
    if (w == 3 && !g_HasRailgun && g_GameMode == 1) { PlaySynthSound(SND_EMPTY); return; }
    if (w == 4 && !g_HasAK47 && g_GameMode == 1) { PlaySynthSound(SND_EMPTY); return; }

    if (0 >= g_ClipAmmo[w]) {
        PlaySynthSound(SND_EMPTY);
        StartReload();
        return;
    }

    g_ClipAmmo[w]--;
    Vec3 eye = {g_PlayerPos.x, g_PlayerPos.y + 1.62f, g_PlayerPos.z};
    Vec3 dir = GetForwardVector();
    g_MuzzleFlash = 0.07f;
    if (g_WeaponMode == 1) {
        PlaySynthSound(SND_PISTOL);
        g_Recoil = 0.08f;
        g_WeaponPitchKick = 6.5f;
        float pistolDmg = 45.0f + (g_RifleLevel - 1) * 18.0f;
        g_Lasers.push_back({{eye.x + 0.25f, eye.y - 0.15f, eye.z}, eye + dir * 75.0f, {0.2f, 0.9f, 1.0f}, 0.08f});

        for (auto& d : g_Drones) {
            if (!d.alive || d.dying) continue;
            Vec3 toD = d.pos - eye;
            float proj = toD.x * dir.x + toD.y * dir.y + toD.z * dir.z;
            if (proj > 0.0f && 85.0f > proj) {
                Vec3 err = d.pos - (eye + dir * proj);
                if (1.25f > (err.x * err.x + err.y * err.y + err.z * err.z)) {
                    d.hp -= pistolDmg; PlaySynthSound(SND_HIT);
                    if (0.0f >= d.hp) { d.dying = true; d.deathTimer = 2.6f; d.vel = {0.0f, 2.5f, 0.0f}; g_Kills++; }
                    if (0 >= g_ClipAmmo[1]) StartReload();
                    return;
                }
            }
        }
        for (auto& n : g_NPCs) {
            if (!n.alive || n.dying) continue;
            Vec3 nCenter = {n.pos.x, n.pos.y + 0.9f, n.pos.z};
            Vec3 toN = nCenter - eye;
            float proj = toN.x * dir.x + toN.y * dir.y + toN.z * dir.z;
            if (proj > 0.0f && 85.0f > proj) {
                Vec3 err = nCenter - (eye + dir * proj);
                if (1.15f > (err.x * err.x + err.y * err.y + err.z * err.z)) {
                    n.hp -= pistolDmg; PlaySynthSound(SND_HIT);
                    if (0.0f >= n.hp) { n.dying = true; n.deathTimer = 4.5f; if (!n.isFriendly) g_Kills++; }
                    if (0 >= g_ClipAmmo[1]) StartReload();
                    return;
                }
            }
        }
        RayHit hit = CastVoxelRay(eye, dir, 85.0f);
        if (hit.hit) {
            ExplodeAt({hit.x + 0.5f, hit.y + 0.5f, hit.z + 0.5f}, 1.45f, false);
        }
        if (0 >= g_ClipAmmo[1]) StartReload();
    }
    else if (g_WeaponMode == 2) {
        PlaySynthSound(SND_GRENADE);
        g_Recoil = 0.16f;
        g_WeaponPitchKick = 11.0f;
        g_Grenades.push_back({
            eye + dir * 0.9f,
            {dir.x * 28.0f, dir.y * 28.0f + 4.8f, dir.z * 28.0f},
            2.4f, 0.0f
        });
        if (0 >= g_ClipAmmo[2]) StartReload();
    } else if (g_WeaponMode == 3) {
        PlaySynthSound(SND_RAILGUN);
        g_Recoil = 0.20f;
        g_WeaponPitchKick = 9.0f;
        g_Lasers.push_back({{eye.x + 0.25f, eye.y - 0.18f, eye.z}, eye + dir * 60.0f, {0.1f, 1.0f, 0.9f}, 0.22f});

        for (float step = 1.0f; 60.0f >= step; step += 0.65f) {
            Vec3 p = eye + dir * step;
            for (auto& d : g_Drones) {
                if (!d.alive || d.dying) continue;
                Vec3 diff = d.pos - p;
                if (1.6f > (diff.x * diff.x + diff.y * diff.y + diff.z * diff.z)) {
                    d.hp = 0.0f; d.dying = true; d.deathTimer = 2.6f; d.vel = {0.0f, 2.5f, 0.0f}; g_Kills++;
                }
            }
            for (auto& n : g_NPCs) {
                if (!n.alive || n.dying) continue;
                Vec3 diff = Vec3{n.pos.x, n.pos.y + 0.9f, n.pos.z} - p;
                if (1.5f > (diff.x * diff.x + diff.y * diff.y + diff.z * diff.z)) {
                    n.hp = 0.0f; n.dying = true; n.deathTimer = 4.5f; if (!n.isFriendly) g_Kills++;
                }
            }
            int bx = (int)std::floor(p.x), by = (int)std::floor(p.y), bz = (int)std::floor(p.z);
            if (InBounds(bx, by, bz) && by >= 1 && g_World[bx][by][bz] != AIR) {
                uint8_t t = g_World[bx][by][bz];
                g_World[bx][by][bz] = AIR;
                g_MeshDirty = true;
                if (t == TNT) ExplodeInternal({bx + 0.5f, by + 0.5f, bz + 0.5f}, 5.2f);
            }
        }
        CheckStructuralIntegrity();
        if (0 >= g_ClipAmmo[3]) StartReload();
    }
    else if (g_WeaponMode == 4) {
        PlaySynthSound(SND_AK47);
        g_Recoil = 0.12f;
        g_WeaponPitchKick = 4.5f;
        float akDmg = 72.0f + (g_RifleLevel - 1) * 20.0f;
        g_Lasers.push_back({{eye.x + 0.25f, eye.y - 0.15f, eye.z}, eye + dir * 80.0f, {1.0f, 0.78f, 0.15f}, 0.09f});

        for (auto& d : g_Drones) {
            if (!d.alive || d.dying) continue;
            Vec3 toD = d.pos - eye;
            float proj = toD.x * dir.x + toD.y * dir.y + toD.z * dir.z;
            if (proj > 0.0f && 90.0f > proj) {
                Vec3 err = d.pos - (eye + dir * proj);
                if (1.35f > (err.x * err.x + err.y * err.y + err.z * err.z)) {
                    d.hp -= akDmg; PlaySynthSound(SND_HIT);
                    if (0.0f >= d.hp) { d.dying = true; d.deathTimer = 2.6f; d.vel = {0.0f, 2.5f, 0.0f}; g_Kills++; }
                    if (0 >= g_ClipAmmo[4]) StartReload();
                    return;
                }
            }
        }
        for (auto& n : g_NPCs) {
            if (!n.alive || n.dying) continue;
            Vec3 nCenter = {n.pos.x, n.pos.y + 0.9f, n.pos.z};
            Vec3 toN = nCenter - eye;
            float proj = toN.x * dir.x + toN.y * dir.y + toN.z * dir.z;
            if (proj > 0.0f && 90.0f > proj) {
                Vec3 err = nCenter - (eye + dir * proj);
                if (1.25f > (err.x * err.x + err.y * err.y + err.z * err.z)) {
                    n.hp -= akDmg; PlaySynthSound(SND_HIT);
                    if (0.0f >= n.hp) { n.dying = true; n.deathTimer = 4.5f; if (!n.isFriendly) g_Kills++; }
                    if (0 >= g_ClipAmmo[4]) StartReload();
                    return;
                }
            }
        }
        RayHit hit = CastVoxelRay(eye, dir, 90.0f);
        if (hit.hit) {
            ExplodeAt({hit.x + 0.5f, hit.y + 0.5f, hit.z + 0.5f}, 1.75f, false);
        }
        if (0 >= g_ClipAmmo[4]) StartReload();
    }
}
void InitNetwork(int mode) {
    if (g_Sock != INVALID_SOCKET) {
        closesocket(g_Sock);
        g_Sock = INVALID_SOCKET;
    }
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    g_Sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);

    u_long nonBlocking = 1;
    ioctlsocket(g_Sock, FIONBIO, &nonBlocking);

    if (mode == NET_HOST) {
        sockaddr_in local = {};
        local.sin_family = AF_INET;
        local.sin_port = htons(27015);
        local.sin_addr.s_addr = INADDR_ANY;
        if (bind(g_Sock, (sockaddr*)&local, sizeof(local)) == 0) {
            g_NetMode = NET_HOST;
            g_PeerConnected = false;
            PlaySynthSound(SND_BUILD, true);
        }
    } else if (mode == NET_CLIENT) {
        std::string ip = "127.0.0.1";
        std::ifstream f("server_ip.txt");
        if (f.is_open()) {
            std::string line;
            if (std::getline(f, line) && !line.empty()) ip = line;
        }
        g_PeerAddr = {};
        g_PeerAddr.sin_family = AF_INET;
        g_PeerAddr.sin_port = htons(27015);
        inet_pton(AF_INET, ip.c_str(), &g_PeerAddr.sin_addr);
        g_NetMode = NET_CLIENT;
        g_PeerConnected = true;
        PlaySynthSound(SND_RAILGUN, true);
    }
}
void PollNetwork(float dt) {
    if (g_NetMode == NET_OFFLINE || g_Sock == INVALID_SOCKET) return;

    NetPacket pkt;
    sockaddr_in sender = {};
    int senderLen = sizeof(sender);

    while (true) {
        int bytes = recvfrom(g_Sock, (char*)&pkt, sizeof(pkt), 0, (sockaddr*)&sender, &senderLen);
        if (0 >= bytes) break;

        if (g_NetMode == NET_HOST) {
            g_PeerAddr = sender;
            g_PeerConnected = true;
        }
        g_PeerTimeout = 5.0f;

        if (pkt.type == 1) {
            g_RemotePos = {pkt.x, pkt.y, pkt.z};
            g_RemoteYaw = pkt.yaw;
            g_RemotePitch = pkt.pitch;
            g_RemoteWeapon = pkt.blockOrWeapon;
        } else if (pkt.type == 2) {
            ExplodeAt({pkt.x, pkt.y, pkt.z}, pkt.param, true);
        } else if (pkt.type == 3) {
            int bx = (int)pkt.x, by = (int)pkt.y, bz = (int)pkt.z;
            if (InBounds(bx, by, bz)) {
                g_World[bx][by][bz] = pkt.blockOrWeapon;
                g_MeshDirty = true;
            }
        }
    }

    if (g_PeerTimeout > 0.0f) {
        g_PeerTimeout -= dt;
        if (0.0f >= g_PeerTimeout && g_NetMode == NET_HOST) g_PeerConnected = false;
    }

    if (g_AppState == STATE_PLAYING) {
        NetPacket myState = {1, g_PlayerPos.x, g_PlayerPos.y, g_PlayerPos.z, g_Yaw, g_Pitch, 0.0f, (uint8_t)g_WeaponMode};
        SendNetPacket(myState);
    }
}

bool CheckEntityCollision(Vec3 p, float r, float h) {
    for (float dx : {-r, r}) {
        for (float dz : {-r, r}) {
            for (float dy : {0.1f, h * 0.5f, h}) {
                if (GetVoxel((int)std::floor(p.x + dx), (int)std::floor(p.y + dy), (int)std::floor(p.z + dz)) != AIR)
                    return true;
            }
        }
    }
    return false;
}
void DamagePlayer(float dmg) {
    if (g_PlayerDying || g_LevelCleared) return;
    if (g_PlayerArmor > 0.0f) {
        float absorbed = std::min(g_PlayerArmor, dmg);
        g_PlayerArmor -= absorbed;
        dmg -= absorbed;
    }
    g_PlayerHP = std::max(0.0f, g_PlayerHP - dmg);
    g_DamageFlash = 0.45f;
    PlaySynthSound(SND_HIT);
}

void UpdatePhysics(float dt) {
    PollNetwork(dt);

    g_MenuSlide = std::min(1.0f, g_MenuSlide + dt * 3.8f);
    if (g_AppState == STATE_PAUSE) return;

    float timeSpeed = g_FastTime ? 0.08f : 0.004f;
    g_TimeOfDay += dt * timeSpeed;
    if (g_TimeOfDay >= 1.0f) g_TimeOfDay -= 1.0f;
    float sunAngle = (g_TimeOfDay - 0.25f) * 2.0f * PI;
    g_SkyLight = std::clamp(0.58f + std::sin(sunAngle) * 0.45f, 0.16f, 1.0f);

    if (g_Recoil > 0.0f) g_Recoil = std::max(0.0f, g_Recoil - dt * 0.48f);
    if (g_WeaponPitchKick > 0.0f) g_WeaponPitchKick = std::max(0.0f, g_WeaponPitchKick - dt * 32.0f);
    if (g_MuzzleFlash > 0.0f) g_MuzzleFlash = std::max(0.0f, g_MuzzleFlash - dt);
    if (g_DamageFlash > 0.0f) g_DamageFlash = std::max(0.0f, g_DamageFlash - dt * 1.8f);
    if (g_AutoFireCooldown > 0.0f) g_AutoFireCooldown = std::max(0.0f, g_AutoFireCooldown - dt);

    if (g_IsReloading) {
        g_ReloadTimer -= dt;
        if (0.0f >= g_ReloadTimer) FinishReload();
    }

    if (g_AppState != STATE_PLAYING) {
        g_MenuCamAngle += dt * 0.18f;
        int activeDrones = 0, activeNPCs = 0;
        for (const auto& d : g_Drones) if (d.alive && !d.dying) activeDrones++;
        for (const auto& n : g_NPCs) if (n.alive && !n.dying) activeNPCs++;
        if (2 > activeDrones || 6 > activeNPCs) SpawnLevelWave(2, 8, 1);
    }
    if (g_AppState == STATE_PLAYING) {
        if (!g_PlayerDying && !g_IsReloading && g_MouseLeftDown && g_WeaponMode == 4 && 0.0f >= g_AutoFireCooldown) {
            FireWeapon();
            g_AutoFireCooldown = 0.10f;
        }

        if (g_GameMode == 1 && !g_LevelCleared && !g_PlayerDying) {
            int remDrones = 0, remEnemies = 0;
            for (const auto& d : g_Drones) if (d.alive && !d.dying) remDrones++;
            for (const auto& n : g_NPCs) if (n.alive && !n.dying && !n.isFriendly) remEnemies++;

            if (remDrones == 0 && remEnemies == 0) {
                g_LevelCleared = true;
                g_LevelClearTimer = 3.5f;
                g_LastRewardCoins = 60 + g_CurrentLevel * 15;
                g_Coins += g_LastRewardCoins;
                if (MAX_LEVELS > g_CurrentLevel) {
                    g_CurrentLevel++;
                    g_MaxUnlockedLevel = std::max(g_MaxUnlockedLevel, g_CurrentLevel);
                }
                SaveProgress();
                PlaySynthSound(SND_RAILGUN);
            }
        }

        if (g_LevelCleared) {
            g_LevelClearTimer -= dt;
            if (0.0f >= g_LevelClearTimer) GenerateMegacityLevel(g_CurrentLevel);
        }

        if (!g_PlayerDying) {
            float speed = g_Keys[VK_SHIFT] ? 18.0f : 9.5f;
            float radYaw = g_Yaw * PI / 180.0f;
            Vec3 forward = {std::sin(radYaw), 0.0f, std::cos(radYaw)};
            Vec3 right = {std::cos(radYaw), 0.0f, -std::sin(radYaw)};

            Vec3 move = {0, 0, 0};
            if (g_Keys['W']) move = move + forward;
            if (g_Keys['S']) move = move - forward;
            if (g_Keys['D']) move = move - right;
            if (g_Keys['A']) move = move + right;

            float len = std::sqrt(move.x * move.x + move.z * move.z);
            if (len > 0.001f) {
                move.x = (move.x / len) * speed;
                move.z = (move.z / len) * speed;
                g_WalkBob += dt * (g_Keys[VK_SHIFT] ? 14.0f : 9.5f);
            }
            if (g_Keys[VK_SPACE] && g_OnGround) {
                g_PlayerVel.y = 8.6f;
                g_OnGround = false;
            }

            g_PlayerVel.y -= 22.0f * dt;

            Vec3 nextX = {g_PlayerPos.x + move.x * dt, g_PlayerPos.y, g_PlayerPos.z};
            if (!CheckEntityCollision(nextX, 0.32f, 1.75f)) g_PlayerPos.x = nextX.x;

            Vec3 nextZ = {g_PlayerPos.x, g_PlayerPos.y, g_PlayerPos.z + move.z * dt};
            if (!CheckEntityCollision(nextZ, 0.32f, 1.75f)) g_PlayerPos.z = nextZ.z;

            Vec3 nextY = {g_PlayerPos.x, g_PlayerPos.y + g_PlayerVel.y * dt, g_PlayerPos.z};
            if (!CheckEntityCollision(nextY, 0.32f, 1.75f)) {
                g_PlayerPos.y = nextY.y;
                g_OnGround = false;
            } else {
                if (0.0f > g_PlayerVel.y) g_OnGround = true;
                g_PlayerVel.y = 0.0f;
            }
        }

        if (!g_PlayerDying && (-10.0f > g_PlayerPos.y || 0.0f >= g_PlayerHP)) {
            g_PlayerDying = true;
            g_PlayerDeathTimer = 3.2f;
            g_PlayerDeathRoll = 0.0f;
            g_DamageFlash = 1.0f;
            PlaySynthSound(SND_EXPLOSION);
        }

        if (g_PlayerDying) {
            g_PlayerDeathTimer -= dt;
            g_PlayerDeathRoll = std::min(82.0f, g_PlayerDeathRoll + 115.0f * dt);
            g_Pitch = std::max(-45.0f, g_Pitch - 25.0f * dt);
            g_DamageFlash = 0.65f;
            if (0.0f >= g_PlayerDeathTimer) {
                g_PlayerDying = false;
                g_PlayerDeathRoll = 0.0f;
                g_Pitch = -8.0f;
                LoadCurrentModeWorld();
            }
        }
    }
    Vec3 playerEye = {g_PlayerPos.x, g_PlayerPos.y + 1.4f, g_PlayerPos.z};
    for (auto& d : g_Drones) {
        if (!d.alive) continue;
        d.spinAngle += dt * (d.dying ? 950.0f : 420.0f);

        if (d.dying) {
            d.deathTimer -= dt;
            d.vel.y -= 16.0f * dt;
            d.pos = d.pos + d.vel * dt;
            d.tiltAngle += 240.0f * dt;
            if (900 > g_Debris.size()) {
                g_Debris.push_back({d.pos, {0.0f, 1.5f, 0.0f}, {0.2f, 0.2f, 0.2f}, 0.22f, 0.45f});
            }
            if (1.5f >= d.pos.y || 0.0f >= d.deathTimer) {
                d.alive = false;
                static std::mt19937 rngD(99);
                std::uniform_real_distribution<float> vD(-10.0f, 10.0f);
                for (int k = 0; 28 > k; ++k) {
                    Color3 c = (k % 2 == 0) ? Color3{1.0f, 0.45f, 0.05f} : Color3{0.2f, 0.22f, 0.26f};
                    g_Debris.push_back({d.pos, {vD(rngD), std::abs(vD(rngD)) + 4.0f, vD(rngD)}, c, 0.34f, 2.2f});
                }
                ExplodeAt(d.pos, 3.2f, true);
            }
            continue;
        }
        d.hoverPhase += dt * 3.2f;
        Vec3 targetPos = (g_AppState == STATE_PLAYING && !g_PlayerDying) ? playerEye : Vec3{64.0f + std::cos(d.hoverPhase * 0.4f) * 32.0f, 14.0f, 64.0f + std::sin(d.hoverPhase * 0.4f) * 32.0f};
        Vec3 toTarget = targetPos - d.pos;
        float dist = std::sqrt(toTarget.x * toTarget.x + toTarget.y * toTarget.y + toTarget.z * toTarget.z);

        if (dist > 0.1f) {
            Vec3 dirToT = toTarget * (1.0f / dist);
            float moveSpeed = (dist > 18.0f) ? 5.8f : -2.2f;
            d.pos.x += dirToT.x * moveSpeed * dt;
            d.pos.z += dirToT.z * moveSpeed * dt;
            float targetY = std::max(7.0f, targetPos.y + 6.0f + std::sin(d.hoverPhase) * 1.5f);
            d.pos.y += (targetY - d.pos.y) * 2.0f * dt;
        }

        d.shootCooldown -= dt;
        if (55.0f > dist && 0.0f >= d.shootCooldown) {
            d.shootCooldown = std::max(1.1f, 2.3f - g_CurrentLevel * 0.02f);
            Vec3 dirToT = toTarget * (1.0f / std::max(0.1f, dist));
            RayHit wallCheck = CastVoxelRay(d.pos, dirToT, dist);
            if (!wallCheck.hit && g_AppState == STATE_PLAYING && !g_PlayerDying) {
                g_Lasers.push_back({d.pos, playerEye, {1.0f, 0.15f, 0.15f}, 0.16f});
                DamagePlayer(8.0f + g_CurrentLevel * 0.15f);
            } else if (wallCheck.hit) {
                Vec3 wallHitPos = {wallCheck.x + 0.5f, wallCheck.y + 0.5f, wallCheck.z + 0.5f};
                g_Lasers.push_back({d.pos, wallHitPos, {1.0f, 0.25f, 0.1f}, 0.16f});
                ExplodeAt(wallHitPos, 1.45f, true);
            }
        }
    }
    for (auto& n : g_NPCs) {
        if (!n.alive) continue;
        if (n.recoilAnim > 0.0f) n.recoilAnim = std::max(0.0f, n.recoilAnim - dt * 2.5f);

        if (n.dying) {
            n.deathTilt = std::min(90.0f, n.deathTilt + 220.0f * dt);
            n.deathTimer -= dt;
            if (0.0f >= n.deathTimer) {
                n.alive = false;
                static std::mt19937 rngN(77);
                std::uniform_real_distribution<float> vN(-6.5f, 6.5f);
                Color3 partCol = n.isFriendly ? Color3{0.15f, 0.65f, 1.0f} : Color3{0.95f, 0.18f, 0.18f};
                for (int k = 0; 24 > k; ++k) {
                    g_Debris.push_back({
                        {n.pos.x, n.pos.y + 0.5f, n.pos.z},
                        {vN(rngN), std::abs(vN(rngN)) + 3.0f, vN(rngN)},
                        partCol, 0.28f, 2.0f
                    });
                }
                PlaySynthSound(SND_HIT);
            }
            continue;
        }
        n.walkPhase += dt * 7.5f;
        Vec3 bestTarget = playerEye;
        float bestDist = (g_AppState == STATE_PLAYING && !g_PlayerDying) ? 75.0f : 999.0f;
        bool hasTarget = (g_AppState == STATE_PLAYING && !g_PlayerDying);

        if (hasTarget) {
            Vec3 diff = playerEye - n.pos;
            bestDist = std::sqrt(diff.x * diff.x + diff.y * diff.y + diff.z * diff.z);
        } else {
            bestTarget = {64.0f + std::cos(n.walkPhase * 0.2f) * 25.0f, 3.0f, 64.0f + std::sin(n.walkPhase * 0.2f) * 25.0f};
            Vec3 diff = bestTarget - n.pos;
            bestDist = std::sqrt(diff.x * diff.x + diff.y * diff.y + diff.z * diff.z);
        }

        float moveX = std::sin(n.yaw * PI / 180.0f) * 4.5f;
        float moveZ = std::cos(n.yaw * PI / 180.0f) * 4.5f;
        if (bestDist > 11.0f) {
            Vec3 dir = bestTarget - n.pos;
            n.yaw = std::atan2(dir.x, dir.z) * 180.0f / PI;
            moveX = std::sin(n.yaw * PI / 180.0f) * 4.8f;
            moveZ = std::cos(n.yaw * PI / 180.0f) * 4.8f;
        }

        n.vel.y -= 22.0f * dt;
        Vec3 tryX = {n.pos.x + moveX * dt, n.pos.y, n.pos.z};
        if (!CheckEntityCollision(tryX, 0.3f, 1.7f) && tryX.x > 4.0f && (WORLD_X - 4.0f) > tryX.x) n.pos.x = tryX.x;
        else n.yaw += 95.0f;

        Vec3 tryZ = {n.pos.x, n.pos.y, n.pos.z + moveZ * dt};
        if (!CheckEntityCollision(tryZ, 0.3f, 1.7f) && tryZ.z > 4.0f && (WORLD_Z - 4.0f) > tryZ.z) n.pos.z = tryZ.z;
        else n.yaw -= 95.0f;

        Vec3 tryY = {n.pos.x, n.pos.y + n.vel.y * dt, n.pos.z};
        if (!CheckEntityCollision(tryY, 0.3f, 1.7f)) n.pos.y = tryY.y;
        else n.vel.y = 0.0f;

        n.shootCooldown -= dt;
        if (hasTarget && 52.0f > bestDist && 0.0f >= n.shootCooldown) {
            n.shootCooldown = std::max(0.9f, 1.7f - g_CurrentLevel * 0.015f);
            n.recoilAnim = 0.22f;
            Vec3 muzzle = {n.pos.x, n.pos.y + 1.25f, n.pos.z};
            Vec3 toT = bestTarget - muzzle;
            float dLen = std::max(0.1f, std::sqrt(toT.x * toT.x + toT.y * toT.y + toT.z * toT.z));
            Vec3 dir = toT * (1.0f / dLen);

            RayHit wHit = CastVoxelRay(muzzle, dir, dLen);
            if (wHit.hit) {
                Vec3 imp = {wHit.x + 0.5f, wHit.y + 0.5f, wHit.z + 0.5f};
                g_Lasers.push_back({muzzle, imp, {1.0f, 0.35f, 0.1f}, 0.12f});
                ExplodeAt(imp, 1.25f, true);
            } else {
                g_Lasers.push_back({muzzle, bestTarget, {1.0f, 0.35f, 0.1f}, 0.12f});
                DamagePlayer(5.0f + g_CurrentLevel * 0.12f);
            }
        }
    }
    for (size_t i = 0; g_Lasers.size() > i;) {
        g_Lasers[i].life -= dt;
        if (0.0f >= g_Lasers[i].life) { g_Lasers[i] = g_Lasers.back(); g_Lasers.pop_back(); continue; }
        ++i;
    }

    for (size_t i = 0; g_Grenades.size() > i;) {
        g_Grenades[i].fuse -= dt;
        g_Grenades[i].spin += 480.0f * dt;
        g_Grenades[i].vel.y -= 19.0f * dt;
        Vec3 nextP = g_Grenades[i].pos + g_Grenades[i].vel * dt;
        bool hitVoxel = GetVoxel((int)std::floor(nextP.x), (int)std::floor(nextP.y), (int)std::floor(nextP.z)) != AIR;
        if (hitVoxel || 0.0f >= g_Grenades[i].fuse) {
            Vec3 blastP = g_Grenades[i].pos;
            g_Grenades[i] = g_Grenades.back(); g_Grenades.pop_back();
            ExplodeAt(blastP, 4.5f, false);
            continue;
        }
        g_Grenades[i].pos = nextP;
        ++i;
    }

    for (size_t i = 0; g_Debris.size() > i;) {
        g_Debris[i].life -= dt;
        if (0.0f >= g_Debris[i].life) { g_Debris[i] = g_Debris.back(); g_Debris.pop_back(); continue; }
        g_Debris[i].vel.y -= 21.0f * dt;
        g_Debris[i].pos = g_Debris[i].pos + g_Debris[i].vel * dt;
        if (1.18f > g_Debris[i].pos.y) {
            g_Debris[i].pos.y = 1.18f;
            g_Debris[i].vel.y *= -0.45f; g_Debris[i].vel.x *= 0.72f; g_Debris[i].vel.z *= 0.72f;
        }
        ++i;
    }
}
void DrawBox(Vec3 c, float sx, float sy, float sz, Color3 col) {
    float hx = sx * 0.5f, hy = sy * 0.5f, hz = sz * 0.5f;
    glColor3f(col.r, col.g, col.b);
    glBegin(GL_QUADS);
    glVertex3f(c.x - hx, c.y + hy, c.z - hz); glVertex3f(c.x - hx, c.y + hy, c.z + hz);
    glVertex3f(c.x + hx, c.y + hy, c.z + hz); glVertex3f(c.x + hx, c.y + hy, c.z - hz);

    glVertex3f(c.x - hx, c.y - hy, c.z + hz); glVertex3f(c.x + hx, c.y - hy, c.z + hz);
    glVertex3f(c.x + hx, c.y + hy, c.z + hz); glVertex3f(c.x - hx, c.y + hy, c.z + hz);

    glVertex3f(c.x + hx, c.y - hy, c.z - hz); glVertex3f(c.x - hx, c.y - hy, c.z - hz);
    glVertex3f(c.x - hx, c.y + hy, c.z - hz); glVertex3f(c.x + hx, c.y + hy, c.z - hz);

    glVertex3f(c.x + hx, c.y - hy, c.z + hz); glVertex3f(c.x + hx, c.y - hy, c.z - hz);
    glVertex3f(c.x + hx, c.y + hy, c.z - hz); glVertex3f(c.x + hx, c.y + hy, c.z + hz);

    glVertex3f(c.x - hx, c.y - hy, c.z - hz); glVertex3f(c.x - hx, c.y - hy, c.z + hz);
    glVertex3f(c.x - hx, c.y + hy, c.z + hz); glVertex3f(c.x - hx, c.y + hy, c.z - hz);
    glEnd();
}

void DrawWireCube(int bx, int by, int bz) {
    float x0 = bx - 0.01f, y0 = by - 0.01f, z0 = bz - 0.01f;
    float x1 = bx + 1.01f, y1 = by + 1.01f, z1 = bz + 1.01f;
    glLineWidth(2.0f);
    glColor3f(0.1f, 0.95f, 1.0f);
    glBegin(GL_LINES);
    glVertex3f(x0,y0,z0); glVertex3f(x1,y0,z0); glVertex3f(x1,y0,z0); glVertex3f(x1,y0,z1);
    glVertex3f(x1,y0,z1); glVertex3f(x0,y0,z1); glVertex3f(x0,y0,z1); glVertex3f(x0,y0,z0);
    glVertex3f(x0,y1,z0); glVertex3f(x1,y1,z0); glVertex3f(x1,y1,z0); glVertex3f(x1,y1,z1);
    glVertex3f(x1,y1,z1); glVertex3f(x0,y1,z1); glVertex3f(x0,y1,z1); glVertex3f(x0,y1,z0);
    glVertex3f(x0,y0,z0); glVertex3f(x0,y1,z0); glVertex3f(x1,y0,z0); glVertex3f(x1,y1,z0);
    glVertex3f(x1,y0,z1); glVertex3f(x1,y1,z1); glVertex3f(x0,y0,z1); glVertex3f(x0,y1,z1);
    glEnd();
}
void DrawRealisticGrenade(float scale) {
    glPushMatrix();
    glScalef(scale, scale, scale);

    Color3 olive = {0.22f, 0.38f, 0.20f};
    Color3 darkOlive = {0.15f, 0.26f, 0.14f};
    Color3 steel = {0.62f, 0.65f, 0.70f};
    Color3 brass = {0.92f, 0.75f, 0.18f};

    DrawBox({0.0f, 0.0f, 0.0f}, 0.34f, 0.24f, 0.34f, olive);
    DrawBox({0.0f, 0.14f, 0.0f}, 0.26f, 0.10f, 0.26f, darkOlive);
    DrawBox({0.0f, -0.14f, 0.0f}, 0.26f, 0.10f, 0.26f, darkOlive);
    DrawBox({0.0f, 0.05f, 0.0f}, 0.37f, 0.04f, 0.37f, darkOlive);
    DrawBox({0.0f, -0.05f, 0.0f}, 0.37f, 0.04f, 0.37f, darkOlive);
    DrawBox({0.0f, 0.0f, 0.0f}, 0.37f, 0.22f, 0.05f, darkOlive);
    DrawBox({0.0f, 0.0f, 0.0f}, 0.05f, 0.22f, 0.37f, darkOlive);

    DrawBox({0.0f, 0.24f, 0.0f}, 0.11f, 0.12f, 0.11f, steel);
    DrawBox({0.13f, 0.12f, 0.0f}, 0.04f, 0.30f, 0.08f, steel);
    DrawBox({-0.11f, 0.25f, 0.0f}, 0.12f, 0.12f, 0.03f, brass);
    glPopMatrix();
}

void DrawRealisticArmor(int tier) {
    Color3 vestCol = (tier == 2) ? Color3{0.22f, 0.55f, 0.85f} : Color3{0.24f, 0.32f, 0.26f};
    Color3 plateCol = (tier == 2) ? Color3{0.12f, 0.16f, 0.22f} : Color3{0.18f, 0.20f, 0.22f};
    Color3 strapCol = {0.10f, 0.11f, 0.13f};

    DrawBox({0.0f, 0.05f, 0.0f}, 0.62f, 0.72f, 0.30f, vestCol);
    DrawBox({0.0f, 0.10f, 0.16f}, 0.44f, 0.48f, 0.06f, plateCol);
    DrawBox({0.0f, 0.10f, -0.16f}, 0.44f, 0.48f, 0.06f, plateCol);
    DrawBox({-0.21f, 0.48f, 0.0f}, 0.14f, 0.16f, 0.28f, strapCol);
    DrawBox({0.21f, 0.48f, 0.0f}, 0.14f, 0.16f, 0.28f, strapCol);
    DrawBox({-0.16f, -0.18f, 0.18f}, 0.12f, 0.18f, 0.07f, strapCol);
    DrawBox({0.0f, -0.18f, 0.18f}, 0.12f, 0.18f, 0.07f, strapCol);
    DrawBox({0.16f, -0.18f, 0.18f}, 0.12f, 0.18f, 0.07f, strapCol);
}
void DrawDetailedWeaponModel(int weaponId, int skinId, float reloadPhase = 0.0f) {
    Color3 bodyCol = GetWeaponSkinColor(skinId);
    Color3 woodCol = {0.56f, 0.26f, 0.07f};
    Color3 darkSteel = {0.14f, 0.16f, 0.19f};
    Color3 silver = {0.65f, 0.68f, 0.72f};

    // Плавно 0 -> 1 -> 0 в процессе перезарядки
    float animCurve = std::sin(reloadPhase * PI);

    if (weaponId == 1) {
        // === ТАКТИЧЕСКИЙ ПИСТОЛЕТ (20/40) ===
        float slideBack = (reloadPhase > 0.72f) ? std::sin((reloadPhase - 0.72f) / 0.28f * PI) * 0.10f : 0.0f;
        DrawBox({0.0f, 0.06f, -0.06f + slideBack}, 0.08f, 0.09f, 0.42f, bodyCol); // Затвор
        DrawBox({0.0f, 0.01f, -0.04f}, 0.07f, 0.04f, 0.38f, darkSteel);             // Рамка
        DrawBox({0.0f, 0.06f, -0.29f}, 0.04f, 0.04f, 0.06f, silver);                // Ствол
        DrawBox({0.0f, 0.12f, 0.11f + slideBack}, 0.05f, 0.03f, 0.03f, silver);     // Целик
        DrawBox({0.0f, 0.12f, -0.24f + slideBack}, 0.02f, 0.03f, 0.03f, {0.1f, 1.0f, 0.4f}); // Мушка
        glPushMatrix();
        glTranslatef(0.0f, -0.11f, 0.11f);
        glRotatef(-16.0f, 1.0f, 0.0f, 0.0f);
        DrawBox({0.0f, 0.0f, 0.0f}, 0.07f, 0.24f, 0.11f, darkSteel);                // Рукоятка
        // Выдвигающаяся при перезарядке обойма
        DrawBox({0.0f, -0.04f - animCurve * 0.24f, 0.0f}, 0.05f, 0.22f, 0.08f, silver);
        glPopMatrix();
    } else if (weaponId == 2) {
        // === РЕВОЛЬВЕРНЫЙ ГРАНАТОМЁТ M32 (6/18) ===
        DrawBox({0.0f, 0.05f, -0.28f}, 0.12f, 0.12f, 0.46f, darkSteel);
        // Откидывающийся вбок барабан при перезарядке
        glPushMatrix();
        glTranslatef(-animCurve * 0.16f, -animCurve * 0.05f, 0.02f);
        glRotatef(reloadPhase * 360.0f, 0.0f, 0.0f, 1.0f);
        DrawBox({0.0f, 0.02f, 0.0f}, 0.24f, 0.24f, 0.24f, bodyCol);
        DrawBox({0.0f, 0.02f, 0.0f}, 0.26f, 0.10f, 0.22f, darkSteel);
        glPopMatrix();
        DrawBox({0.0f, 0.04f, 0.34f}, 0.09f, 0.12f, 0.32f, darkSteel);
        DrawBox({0.0f, -0.12f, 0.16f}, 0.08f, 0.20f, 0.09f, darkSteel);
        DrawBox({0.0f, -0.07f, -0.26f}, 0.07f, 0.14f, 0.07f, darkSteel);
    }
    else if (weaponId == 30) {
        // === ФУТУРИСТИЧНЫЙ РЕЛЬСОТРОН (5/15) ===
        float railSpread = animCurve * 0.07f; // Раскрытие магнитных рельсов при охлаждении
        DrawBox({0.0f, 0.02f, 0.15f}, 0.14f, 0.18f, 0.55f, bodyCol);
        DrawBox({0.0f, 0.08f + railSpread, -0.35f}, 0.12f, 0.05f, 0.65f, darkSteel);
        DrawBox({0.0f, -0.03f - railSpread, -0.35f}, 0.12f, 0.05f, 0.65f, darkSteel);
        DrawBox({0.0f, 0.025f, -0.32f}, 0.05f, 0.04f, 0.60f, {0.1f, 0.95f, 1.0f});
        DrawBox({0.0f, -0.13f, 0.05f}, 0.08f, 0.20f, 0.10f, darkSteel);
    } else if (weaponId == 4) {
        // === АВТОМАТ КАЛАШНИКОВА АК-47 (30/90) ===
        float boltBack = (reloadPhase > 0.72f) ? std::sin((reloadPhase - 0.72f) / 0.28f * PI) * 0.12f : 0.0f;
        DrawBox({0.0f, 0.03f, 0.02f}, 0.09f, 0.12f, 0.46f, bodyCol);
        DrawBox({0.05f, 0.05f, -0.04f + boltBack}, 0.03f, 0.02f, 0.05f, silver); // Затворная рама АК
        DrawBox({0.0f, 0.01f, 0.42f}, 0.08f, 0.15f, 0.34f, woodCol);
        DrawBox({0.0f, 0.02f, -0.34f}, 0.09f, 0.10f, 0.26f, woodCol);
        DrawBox({0.0f, 0.07f, -0.34f}, 0.05f, 0.04f, 0.26f, darkSteel);
        DrawBox({0.0f, 0.04f, -0.62f}, 0.035f, 0.035f, 0.32f, darkSteel);
        DrawBox({0.0f, 0.09f, -0.72f}, 0.02f, 0.06f, 0.03f, darkSteel);
        glPushMatrix();
        glTranslatef(0.0f, -0.11f, 0.16f);
        glRotatef(-18.0f, 1.0f, 0.0f, 0.0f);
        DrawBox({0.0f, 0.0f, 0.0f}, 0.07f, 0.20f, 0.09f, woodCol);
        glPopMatrix();

        // Изогнутый рожок АК-47: отстёгивается вниз и вперёд во время перезарядки
        glPushMatrix();
        glTranslatef(0.0f, -0.12f - animCurve * 0.28f, -0.06f - animCurve * 0.12f);
        glRotatef(18.0f + animCurve * 35.0f, 1.0f, 0.0f, 0.0f);
        DrawBox({0.0f, 0.0f, 0.0f}, 0.07f, 0.20f, 0.11f, darkSteel);
        glTranslatef(0.0f, -0.14f, -0.03f);
        glRotatef(16.0f, 1.0f, 0.0f, 0.0f);
        DrawBox({0.0f, 0.0f, 0.0f}, 0.07f, 0.18f, 0.10f, darkSteel);
        glPopMatrix();
    }
}
void DrawShopShowcase(float dt) {
    g_PreviewAngle += dt * 55.0f;

    glEnable(GL_DEPTH_TEST);
    glClear(GL_DEPTH_BUFFER_BIT);
    glViewport(g_Width / 2, 0, g_Width / 2, g_Height);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(45.0, (double)(g_Width / 2) / std::max(1, g_Height), 0.1, 50.0);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(0.0, 0.65, 2.25, 0.0, 0.05, 0.0, 0.0, 1.0, 0.0);

    glPushMatrix();
    glRotatef(g_PreviewAngle, 0.0f, 1.0f, 0.0f);
    DrawBox({0.0f, -0.48f, 0.0f}, 1.35f, 0.08f, 1.35f, {0.10f, 0.14f, 0.20f});
    DrawBox({0.0f, -0.43f, 0.0f}, 1.15f, 0.03f, 1.15f, {0.10f, 0.85f, 1.0f});

    if (g_ShopPreviewType == 0) DrawDetailedWeaponModel(1, g_SelectedSkin, 0.0f);
    else if (g_ShopPreviewType == 1) DrawDetailedWeaponModel(2, g_SelectedSkin, 0.0f);
    else if (g_ShopPreviewType == 2) DrawDetailedWeaponModel(30, g_SelectedSkin, 0.0f);
    else if (g_ShopPreviewType == 3) DrawDetailedWeaponModel(4, g_SelectedSkin, 0.0f);
    else if (g_ShopPreviewType == 4) DrawRealisticArmor(g_ArmorTier == 0 ? 1 : g_ArmorTier);
    else if (g_ShopPreviewType == 5) DrawRealisticGrenade(1.35f);
    glPopMatrix();

    glViewport(0, 0, g_Width, g_Height);
    glDisable(GL_DEPTH_TEST);
}

void DrawDroneModel(const EnemyDrone& d) {
    glPushMatrix();
    glTranslatef(d.pos.x, d.pos.y, d.pos.z);
    glRotatef(d.dying ? d.tiltAngle : 14.0f, 1.0f, 0.0f, d.dying ? 1.0f : 0.0f);

    Color3 bodyCol = d.dying ? Color3{1.0f, 0.25f, 0.0f} : Color3{0.16f, 0.18f, 0.22f};
    DrawBox({0, 0, 0}, 1.15f, 0.45f, 1.15f, bodyCol);
    DrawBox({0, 0, 0.54f}, 0.55f, 0.22f, 0.15f, {1.0f, 0.12f, 0.12f});

    for (float rx : {-0.75f, 0.75f}) {
        for (float rz : {-0.75f, 0.75f}) {
            glPushMatrix();
            glTranslatef(rx, 0.28f, rz);
            glRotatef(d.spinAngle, 0.0f, 1.0f, 0.0f);
            DrawBox({0, 0, 0}, 0.85f, 0.05f, 0.16f, {0.35f, 0.85f, 1.0f});
            glPopMatrix();
        }
    }
    glPopMatrix();

    if (0.55f > g_SkyLight && !d.dying) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glBegin(GL_TRIANGLES);
        glColor4f(1.0f, 0.25f, 0.15f, 0.42f);
        glVertex3f(d.pos.x, d.pos.y - 0.2f, d.pos.z);
        glColor4f(1.0f, 0.25f, 0.15f, 0.0f);
        glVertex3f(d.pos.x - 3.5f, 1.0f, d.pos.z - 3.5f);
        glVertex3f(d.pos.x + 3.5f, 1.0f, d.pos.z + 3.5f);
        glEnd();
        glDisable(GL_BLEND);
    }
}
void DrawNPCModel(const GroundNPC& n) {
    Color3 armor = n.isFriendly ? Color3{0.12f, 0.55f, 0.95f} : Color3{0.92f, 0.18f, 0.18f};
    if (n.dying) armor = {0.35f, 0.10f, 0.10f};
    Color3 visor = n.isFriendly ? Color3{0.35f, 0.95f, 1.0f} : Color3{1.0f, 0.85f, 0.15f};
    float step = n.dying ? 0.0f : std::sin(n.walkPhase) * 0.24f;

    glPushMatrix();
    glTranslatef(n.pos.x, n.pos.y, n.pos.z);
    glRotatef(n.yaw, 0.0f, 1.0f, 0.0f);
    glRotatef(-n.deathTilt, 1.0f, 0.0f, 0.0f);

    DrawBox({-0.16f, 0.35f, step}, 0.22f, 0.70f, 0.24f, {0.18f, 0.20f, 0.24f});
    DrawBox({0.16f, 0.35f, -step}, 0.22f, 0.70f, 0.24f, {0.18f, 0.20f, 0.24f});
    DrawBox({0.0f, 1.05f, 0.0f}, 0.62f, 0.75f, 0.36f, armor);
    DrawBox({0.0f, 1.62f, 0.0f}, 0.42f, 0.42f, 0.42f, armor);
    DrawBox({0.0f, 1.64f, 0.18f}, 0.34f, 0.14f, 0.12f, visor);
    DrawBox({-0.40f, 1.05f, -step}, 0.18f, 0.62f, 0.20f, armor);
    DrawBox({0.38f, 1.12f, 0.25f - n.recoilAnim}, 0.12f, 0.14f, 0.65f, {0.12f, 0.14f, 0.18f});
    glPopMatrix();
}

struct UIButton {
    int id, x, y, w, h;
    const char* label;
    Color3 accent;
};

std::vector<UIButton> g_ActiveButtons;

void DrawMenuButton(int id, int x, int y, int w, int h, const char* label, Color3 accent, int mx, int my) {
    g_ActiveButtons.push_back({id, x, y, w, h, label, accent});
    bool hover = (mx >= x && (x + w) >= mx && my >= y && (y + h) >= my);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(hover ? accent.r * 0.45f : 0.08f, hover ? accent.g * 0.45f : 0.10f, hover ? accent.b * 0.45f : 0.15f, 0.88f);
    glBegin(GL_QUADS);
    glVertex2i(x, y); glVertex2i(x + w, y); glVertex2i(x + w, y + h); glVertex2i(x, y + h);
    glEnd();
    glDisable(GL_BLEND);

    glColor3f(accent.r, accent.g, accent.b);
    glBegin(GL_QUADS);
    glVertex2i(x, y); glVertex2i(x + 6, y); glVertex2i(x + 6, y + h); glVertex2i(x, y + h);
    glEnd();

    glLineWidth(hover ? 2.0f : 1.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2i(x, y); glVertex2i(x + w, y); glVertex2i(x + w, y + h); glVertex2i(x, y + h);
    glEnd();

    DrawHUDText((float)(x + 22), (float)(y + h / 2 + 6), label, hover ? Color3{1.0f, 1.0f, 1.0f} : Color3{0.88f, 0.92f, 0.96f});
}
void RenderFrame() {
    if (g_MeshDirty) RebuildWorldMesh();

    glViewport(0, 0, g_Width, g_Height);
    float skyR = 0.02f + 0.16f * g_SkyLight;
    float skyG = 0.03f + 0.34f * g_SkyLight;
    float skyB = 0.07f + 0.58f * g_SkyLight;
    glClearColor(skyR, skyG, skyB, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    float fogCol[4] = {skyR, skyG, skyB, 1.0f};
    glFogfv(GL_FOG_COLOR, fogCol);
    float farDist = (g_GraphicsQuality == 0) ? 110.0f : ((g_GraphicsQuality == 1) ? 175.0f : 260.0f);
    glFogf(GL_FOG_START, farDist * 0.25f);
    glFogf(GL_FOG_END, farDist * 0.92f);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(g_PlayerFOV, (double)g_Width / std::max(1, g_Height), 0.1, farDist);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    Vec3 eye, dir;
    bool inWorldCam = (g_AppState == STATE_PLAYING || g_AppState == STATE_PAUSE || (g_AppState == STATE_SHOP && g_PrevState == STATE_PAUSE) || (g_AppState == STATE_SETTINGS && g_PrevState == STATE_PAUSE));
    if (!inWorldCam) {
        float camX = 64.0f + std::cos(g_MenuCamAngle) * 44.0f;
        float camZ = 64.0f + std::sin(g_MenuCamAngle) * 44.0f;
        eye = {camX, 26.0f, camZ};
        gluLookAt(eye.x, eye.y, eye.z, 64.0f, 9.0f, 64.0f, 0.0, 1.0, 0.0);
    } else {
        float eyeHeight = g_PlayerDying ? std::max(0.35f, 1.62f * (1.0f - g_PlayerDeathRoll / 90.0f)) : 1.62f;
        eye = {g_PlayerPos.x, g_PlayerPos.y + eyeHeight, g_PlayerPos.z};
        dir = GetForwardVector();
        glRotatef(g_PlayerDeathRoll, 0.0f, 0.0f, 1.0f);
        gluLookAt(eye.x, eye.y, eye.z, eye.x + dir.x, eye.y + dir.y, eye.z + dir.z, 0.0, 1.0, 0.0);
    }
    if (!g_WorldMesh.empty()) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, g_AtlasTex);
        glEnableClientState(GL_VERTEX_ARRAY);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glEnableClientState(GL_COLOR_ARRAY);

        glVertexPointer(3, GL_FLOAT, sizeof(Vertex), &g_WorldMesh[0].x);
        glTexCoordPointer(2, GL_FLOAT, sizeof(Vertex), &g_WorldMesh[0].u);
        glColorPointer(3, GL_FLOAT, sizeof(Vertex), &g_WorldMesh[0].r);
        glDrawArrays(GL_QUADS, 0, (GLsizei)g_WorldMesh.size());

        glDisableClientState(GL_COLOR_ARRAY);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        glDisableClientState(GL_VERTEX_ARRAY);
        glDisable(GL_TEXTURE_2D);
    }

    int aliveDrones = 0, aliveEnemies = 0;
    for (const auto& d : g_Drones) {
        if (d.alive) { DrawDroneModel(d); if (!d.dying) aliveDrones++; }
    }
    for (const auto& n : g_NPCs) {
        if (n.alive) { DrawNPCModel(n); if (!n.isFriendly && !n.dying) aliveEnemies++; }
    }
    if (g_NetMode != NET_OFFLINE && g_PeerConnected) {
        DrawBox({g_RemotePos.x, g_RemotePos.y + 0.9f, g_RemotePos.z}, 0.65f, 1.75f, 0.65f, {0.15f, 0.85f, 0.45f});
        DrawBox({g_RemotePos.x, g_RemotePos.y + 1.55f, g_RemotePos.z}, 0.45f, 0.45f, 0.45f, {0.95f, 0.85f, 0.65f});
    }
    for (const auto& d : g_Debris) DrawBox(d.pos, d.size, d.size, d.size, d.col);
    for (const auto& g : g_Grenades) {
        glPushMatrix();
        glTranslatef(g.pos.x, g.pos.y, g.pos.z);
        glRotatef(g.spin, 1.0f, 1.0f, 0.0f);
        DrawRealisticGrenade(0.95f);
        glPopMatrix();
    }
    glLineWidth(3.0f);
    glBegin(GL_LINES);
    for (const auto& l : g_Lasers) {
        glColor3f(l.col.r, l.col.g, l.col.b);
        glVertex3f(l.start.x, l.start.y, l.start.z);
        glVertex3f(l.end.x, l.end.y, l.end.z);
    }
    glEnd();

    if (g_AppState == STATE_PLAYING && !g_PlayerDying) {
        RayHit lookHit = CastVoxelRay(eye, dir, 45.0f);
        if (lookHit.hit) DrawWireCube(lookHit.x, lookHit.y, lookHit.z);

        glClear(GL_DEPTH_BUFFER_BIT);
        glLoadIdentity();
        float bobX = std::cos(g_WalkBob) * 0.015f;
        float bobY = std::abs(std::sin(g_WalkBob)) * 0.015f;

        float reloadPhase = g_IsReloading ? std::clamp(1.0f - (g_ReloadTimer / g_ReloadDuration), 0.0f, 1.0f) : 0.0f;
        float reloadTiltZ = std::sin(reloadPhase * PI) * 32.0f;
        float reloadDropY = std::sin(reloadPhase * PI) * -0.07f;

        glPushMatrix();
        glTranslatef(0.34f + bobX, -0.26f - bobY + reloadDropY, -0.66f + g_Recoil);
        glRotatef(3.0f, 0.0f, 1.0f, 0.0f);
        glRotatef(g_WeaponPitchKick, 1.0f, 0.0f, 0.0f);
        glRotatef(reloadTiltZ, 0.0f, 0.0f, 1.0f);

        int modelId = (g_WeaponMode == 3) ? 30 : g_WeaponMode;
        DrawDetailedWeaponModel(modelId, g_SelectedSkin, reloadPhase);
        if (g_MuzzleFlash > 0.0f && !g_IsReloading) {
            DrawBox({0.0f, 0.04f, -0.82f}, 0.18f, 0.18f, 0.14f, {1.0f, 0.85f, 0.25f});
        }
        glPopMatrix();
    }
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, g_Width, g_Height, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_FOG);

    POINT mPos;
    GetCursorPos(&mPos);
    ScreenToClient(g_Hwnd, &mPos);
    g_ActiveButtons.clear();

    int slideOffset = (int)((1.0f - g_MenuSlide) * -420.0f);
    char buf[192];

    if (g_AppState == STATE_MENU) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(0.03f, 0.05f, 0.09f, 0.80f);
        glBegin(GL_QUADS);
        glVertex2i(0, 0); glVertex2i(460 + slideOffset, 0); glVertex2i(460 + slideOffset, g_Height); glVertex2i(0, g_Height);
        glEnd();
        glDisable(GL_BLEND);

        DrawHUDText((float)(48 + slideOffset), 85.0f, "B L A S T L I N E   v4.0", {0.15f, 0.92f, 1.0f});
        snprintf(buf, sizeof(buf), "CAMPAIGN: LEVEL %d / %d   |   COINS: %d", g_CurrentLevel, MAX_LEVELS, g_Coins);
        DrawHUDText((float)(48 + slideOffset), 118.0f, buf, {0.98f, 0.80f, 0.18f});

        snprintf(buf, sizeof(buf), "PLAY CAMPAIGN (LEVEL %d)", g_CurrentLevel);
        DrawMenuButton(1, 48 + slideOffset, 165, 350, 48, buf, {0.10f, 0.85f, 0.45f}, mPos.x, mPos.y);
        DrawMenuButton(2, 48 + slideOffset, 225, 350, 48, "PLAY SANDBOX BUILDER", {0.15f, 0.75f, 1.0f}, mPos.x, mPos.y);
        DrawMenuButton(7, 48 + slideOffset, 285, 350, 48, "ARMORY / SHOP (3D SHOWCASE)", {0.98f, 0.75f, 0.15f}, mPos.x, mPos.y);
        DrawMenuButton(3, 48 + slideOffset, 345, 350, 48, "MULTIPLAYER: HOST LAN", {0.95f, 0.55f, 0.10f}, mPos.x, mPos.y);
        DrawMenuButton(4, 48 + slideOffset, 405, 350, 48, "MULTIPLAYER: JOIN LAN", {0.85f, 0.45f, 0.95f}, mPos.x, mPos.y);
        DrawMenuButton(5, 48 + slideOffset, 465, 350, 48, "SETTINGS (AUDIO & GFX)", {0.65f, 0.75f, 0.85f}, mPos.x, mPos.y);
        DrawMenuButton(6, 48 + slideOffset, 525, 350, 48, "EXIT TO DESKTOP", {0.95f, 0.22f, 0.22f}, mPos.x, mPos.y);
    }
    else if (g_AppState == STATE_PAUSE) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(0.02f, 0.04f, 0.08f, 0.82f);
        glBegin(GL_QUADS);
        glVertex2i(0, 0); glVertex2i(g_Width, 0); glVertex2i(g_Width, g_Height); glVertex2i(0, g_Height);
        glEnd();
        glDisable(GL_BLEND);

        int px = g_Width / 2 - 190;
        DrawHUDText((float)px, 140.0f, "GAME PAUSED", {0.15f, 0.92f, 1.0f});
        snprintf(buf, sizeof(buf), "LEVEL %d / %d   |   COINS: %d", g_CurrentLevel, MAX_LEVELS, g_Coins);
        DrawHUDText((float)px, 175.0f, buf, {0.98f, 0.80f, 0.18f});

        DrawMenuButton(30, px, 220, 380, 52, "RESUME GAME", {0.10f, 0.85f, 0.45f}, mPos.x, mPos.y);
        DrawMenuButton(31, px, 288, 380, 52, "ARMORY / SHOP", {0.98f, 0.75f, 0.15f}, mPos.x, mPos.y);
        DrawMenuButton(32, px, 356, 380, 52, "SETTINGS", {0.25f, 0.80f, 1.0f}, mPos.x, mPos.y);
        DrawMenuButton(33, px, 424, 380, 52, "QUIT TO MAIN MENU", {0.95f, 0.22f, 0.22f}, mPos.x, mPos.y);
    }
    else if (g_AppState == STATE_SHOP) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(0.03f, 0.05f, 0.09f, 0.92f);
        glBegin(GL_QUADS);
        glVertex2i(0, 0); glVertex2i(g_Width, 0); glVertex2i(g_Width, g_Height); glVertex2i(0, g_Height);
        glEnd();
        glDisable(GL_BLEND);

        int sx = 64;
        snprintf(buf, sizeof(buf), "ARMORY & 3D SHOWCASE   |   COINS: %d", g_Coins);
        DrawHUDText((float)sx, 75.0f, buf, {0.98f, 0.82f, 0.15f});

        snprintf(buf, sizeof(buf), "UPGRADE PISTOL (LVL %d -> %d) - 120 COINS", g_RifleLevel, g_RifleLevel + 1);
        DrawMenuButton(20, sx, 110, 500, 40, buf, {0.15f, 0.85f, 0.45f}, mPos.x, mPos.y);

        snprintf(buf, sizeof(buf), g_HasAK47 ? "KALASHNIKOV AK-47 [4] [OWNED]" : "BUY KALASHNIKOV AK-47 [4] - 220 COINS");
        DrawMenuButton(27, sx, 158, 500, 40, buf, {0.95f, 0.65f, 0.15f}, mPos.x, mPos.y);

        snprintf(buf, sizeof(buf), g_HasLauncher ? "M32 GRENADE LAUNCHER [2] [OWNED]" : "BUY M32 LAUNCHER [2] - 150 COINS");
        DrawMenuButton(21, sx, 206, 500, 40, buf, {0.95f, 0.45f, 0.15f}, mPos.x, mPos.y);

        snprintf(buf, sizeof(buf), g_HasRailgun ? "RAILGUN PIERCER [3] [OWNED]" : "BUY RAILGUN PIERCER [3] - 350 COINS");
        DrawMenuButton(22, sx, 254, 500, 40, buf, {0.15f, 0.85f, 1.0f}, mPos.x, mPos.y);

        const char* armorLabel = (g_ArmorTier == 0) ? "BUY KEVLAR ARMOR (+50 AP) - 80 COINS" :
                                 (g_ArmorTier == 1) ? "UPGRADE TITAN ARMOR (+100 AP) - 180 COINS" :
                                                      "TITAN ARMOR (+100 AP) [MAXED]";
        DrawMenuButton(23, sx, 302, 500, 40, armorLabel, {0.30f, 0.65f, 1.0f}, mPos.x, mPos.y);

        snprintf(buf, sizeof(buf), "BUY HAND GRENADES (+3 AMMO, NOW: %d) - 50 COINS", g_GrenadeAmmo);
        DrawMenuButton(24, sx, 350, 500, 40, buf, {0.95f, 0.35f, 0.25f}, mPos.x, mPos.y);

        DrawMenuButton(28, sx, 398, 500, 40, "REFILL ALL WEAPON AMMO (MAX) - 40 COINS", {0.20f, 0.90f, 0.55f}, mPos.x, mPos.y);

        snprintf(buf, sizeof(buf), "SKIN: %s (BUY/SWITCH - 100 COINS)", GetSkinName(g_SelectedSkin));
        DrawMenuButton(25, sx, 446, 500, 40, buf, {0.85f, 0.45f, 0.95f}, mPos.x, mPos.y);

        DrawMenuButton(26, sx, 508, 500, 44, "<-- BACK", {0.95f, 0.25f, 0.25f}, mPos.x, mPos.y);

        DrawShopShowcase(0.016f);
        DrawHUDText((float)(g_Width * 3 / 4 - 110), (float)(g_Height - 90), "3D ITEM PREVIEW (AUTO-ROTATE)", {0.25f, 0.90f, 1.0f});
    }
    else if (g_AppState == STATE_SETTINGS) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(0.03f, 0.05f, 0.09f, 0.88f);
        glBegin(GL_QUADS);
        glVertex2i(0, 0); glVertex2i(g_Width, 0); glVertex2i(g_Width, g_Height); glVertex2i(0, g_Height);
        glEnd();
        glDisable(GL_BLEND);

        int sx = g_Width / 2 - 220;
        DrawHUDText((float)sx, 110.0f, "BLASTLINE // SYSTEM SETTINGS", {0.15f, 0.92f, 1.0f});

        snprintf(buf, sizeof(buf), "MASTER VOLUME: %d%%  (CLICK TO ADJUST)", (int)(g_MasterVolume * 100.0f));
        DrawMenuButton(10, sx, 160, 440, 48, buf, {0.15f, 0.85f, 0.45f}, mPos.x, mPos.y);

        snprintf(buf, sizeof(buf), "GRAPHICS QUALITY: %s", GetQualityName(g_GraphicsQuality));
        DrawMenuButton(11, sx, 225, 440, 48, buf, {0.95f, 0.65f, 0.15f}, mPos.x, mPos.y);

        snprintf(buf, sizeof(buf), "MOUSE SENSITIVITY: %.2f", g_MouseSens);
        DrawMenuButton(12, sx, 290, 440, 48, buf, {0.25f, 0.80f, 1.0f}, mPos.x, mPos.y);

        snprintf(buf, sizeof(buf), "CAMERA FOV: %d DEG", (int)g_PlayerFOV);
        DrawMenuButton(13, sx, 355, 440, 48, buf, {0.80f, 0.50f, 1.0f}, mPos.x, mPos.y);

        DrawMenuButton(14, sx, 440, 440, 50, "<-- BACK", {0.95f, 0.25f, 0.25f}, mPos.x, mPos.y);
    }
    else if (g_AppState == STATE_PLAYING) {
        if (g_DamageFlash > 0.0f) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glColor4f(0.95f, 0.1f, 0.1f, g_DamageFlash * 0.45f);
            glBegin(GL_QUADS);
            glVertex2i(0, 0); glVertex2i(g_Width, 0); glVertex2i(g_Width, g_Height); glVertex2i(0, g_Height);
            glEnd();
            glDisable(GL_BLEND);
        }

        if (!g_PlayerDying) {
            int cx = g_Width / 2, cy = g_Height / 2;
            glColor3f(0.0f, 0.95f, 1.0f);
            glLineWidth(2.0f);
            glBegin(GL_LINES);
            glVertex2i(cx - 12, cy); glVertex2i(cx + 12, cy);
            glVertex2i(cx, cy - 12); glVertex2i(cx, cy + 12);
            glEnd();

            if (g_IsReloading) {
                float prog = std::clamp(1.0f - (g_ReloadTimer / g_ReloadDuration), 0.0f, 1.0f);
                glColor3f(0.10f, 0.12f, 0.16f);
                glBegin(GL_QUADS);
                glVertex2i(cx - 62, cy + 24); glVertex2i(cx + 62, cy + 24);
                glVertex2i(cx + 62, cy + 34); glVertex2i(cx - 62, cy + 34);
                glEnd();

                glColor3f(0.98f, 0.78f, 0.15f);
                glBegin(GL_QUADS);
                glVertex2i(cx - 60, cy + 26); glVertex2i(cx - 60 + (int)(120 * prog), cy + 26);
                glVertex2i(cx - 60 + (int)(120 * prog), cy + 32); glVertex2i(cx - 60, cy + 32);
                glEnd();
                DrawHUDText((float)(cx - 52), (float)(cy + 52), "RELOADING...", {0.98f, 0.82f, 0.20f});
            }
        } else {
            snprintf(buf, sizeof(buf), "YOU WERE ELIMINATED! RESTARTING LEVEL IN %.1f SEC...", std::max(0.0f, g_PlayerDeathTimer));
            DrawHUDText((float)(g_Width / 2 - 240), (float)(g_Height / 2), buf, {1.0f, 0.25f, 0.25f});
        }

        if (g_LevelCleared) {
            snprintf(buf, sizeof(buf), "LEVEL CLEARED! +%d COINS! LOADING LEVEL %d...", g_LastRewardCoins, g_CurrentLevel);
            DrawHUDText((float)(g_Width / 2 - 230), (float)(g_Height / 2 - 40), buf, {0.15f, 0.95f, 0.45f});
        }
        int barX = 24, barY = g_Height - 54, barW = 240, barH = 22;
        glColor3f(0.10f, 0.12f, 0.16f);
        glBegin(GL_QUADS);
        glVertex2i(barX - 2, barY - 2); glVertex2i(barX + barW + 2, barY - 2);
        glVertex2i(barX + barW + 2, barY + barH + 2); glVertex2i(barX - 2, barY + barH + 2);
        glEnd();

        int hpFill = (int)(barW * (g_PlayerHP / std::max(1.0f, g_PlayerMaxHP)));
        glColor3f(g_PlayerHP > 25.0f ? 0.1f : 0.95f, g_PlayerHP > 25.0f ? 0.85f : 0.2f, 0.35f);
        glBegin(GL_QUADS);
        glVertex2i(barX, barY); glVertex2i(barX + hpFill, barY);
        glVertex2i(barX + hpFill, barY + barH); glVertex2i(barX, barY + barH);
        glEnd();

        if (g_PlayerArmor > 0.0f) {
            int armFill = (int)(barW * (g_PlayerArmor / 100.0f));
            glColor3f(0.20f, 0.65f, 1.0f);
            glBegin(GL_QUADS);
            glVertex2i(barX, barY - 12); glVertex2i(barX + armFill, barY - 12);
            glVertex2i(barX + armFill, barY - 4); glVertex2i(barX, barY - 4);
            glEnd();
        }

        snprintf(buf, sizeof(buf), "HP: %d/%d  |  ARMOR: %d  |  GRENADES [G]: %d", (int)g_PlayerHP, (int)g_PlayerMaxHP, (int)g_PlayerArmor, g_GrenadeAmmo);
        DrawHUDText((float)barX, (float)(barY - 20), buf, {1.0f, 1.0f, 1.0f});

        int w = g_WeaponMode;
        if (g_GameMode == 2) {
            snprintf(buf, sizeof(buf), "%s  |  AMMO: INF  |  [B] SHOP  |  BUILD [Q]: %s", GetWeaponName(w), GetMaterialName(g_BuildMaterial));
        } else {
            snprintf(buf, sizeof(buf), "%s  |  AMMO: %d / %d [R]  |  [B] SHOP", GetWeaponName(w), g_ClipAmmo[w], g_ReserveAmmo[w]);
        }
        DrawHUDText((float)(g_Width - 610), (float)(g_Height - 36), buf, (g_ClipAmmo[w] == 0) ? Color3{1.0f, 0.28f, 0.28f} : Color3{0.25f, 0.90f, 1.0f});

        if (g_GameMode == 1) {
            snprintf(buf, sizeof(buf), "CAMPAIGN LEVEL %d/%d  |  COINS: %d  |  DRONES LEFT: %d  |  ENEMIES LEFT: %d  |  [ESC] PAUSE",
                     g_CurrentLevel, MAX_LEVELS, g_Coins, aliveDrones, aliveEnemies);
        } else {
            snprintf(buf, sizeof(buf), "SANDBOX MODE [M]  |  COINS: %d  |  [RMB] Block [Q] Mat [F1-F6] Spawn  |  [ESC] PAUSE", g_Coins);
        }
        DrawHUDText(20.0f, 32.0f, buf, {0.98f, 0.82f, 0.18f});
    }

    glEnable(GL_FOG);
    glEnable(GL_DEPTH_TEST);
}
void HandleMenuClick(int mx, int my) {
    for (const auto& btn : g_ActiveButtons) {
        if (mx >= btn.x && (btn.x + btn.w) >= mx && my >= btn.y && (btn.y + btn.h) >= my) {
            PlaySynthSound(SND_CLICK, true);
            if (btn.id == 1) { g_GameMode = 1; LoadCurrentModeWorld(); g_AppState = STATE_PLAYING; ShowCursor(FALSE); }
            else if (btn.id == 2) { g_GameMode = 2; LoadCurrentModeWorld(); g_AppState = STATE_PLAYING; ShowCursor(FALSE); }
            else if (btn.id == 3) { InitNetwork(NET_HOST); g_GameMode = 1; LoadCurrentModeWorld(); g_AppState = STATE_PLAYING; ShowCursor(FALSE); }
            else if (btn.id == 4) { InitNetwork(NET_CLIENT); g_GameMode = 1; LoadCurrentModeWorld(); g_AppState = STATE_PLAYING; ShowCursor(FALSE); }
            else if (btn.id == 5) { g_PrevState = STATE_MENU; g_AppState = STATE_SETTINGS; g_MenuSlide = 0.0f; }
            else if (btn.id == 6) { SaveProgress(); g_Running = false; PostQuitMessage(0); }
            else if (btn.id == 7) { g_PrevState = STATE_MENU; g_AppState = STATE_SHOP; g_MenuSlide = 0.0f; }
            else if (btn.id == 30) { g_AppState = STATE_PLAYING; ShowCursor(FALSE); }
            else if (btn.id == 31) { g_PrevState = STATE_PAUSE; g_AppState = STATE_SHOP; }
            else if (btn.id == 32) { g_PrevState = STATE_PAUSE; g_AppState = STATE_SETTINGS; }
            else if (btn.id == 33) { g_MouseLeftDown = false; g_AppState = STATE_MENU; g_MenuSlide = 0.0f; ShowCursor(TRUE); }
            else if (btn.id == 20) {
                g_ShopPreviewType = 0;
                if (g_Coins >= 120) { g_Coins -= 120; g_RifleLevel++; SaveProgress(); }
            } else if (btn.id == 27) {
                g_ShopPreviewType = 3;
                if (!g_HasAK47 && g_Coins >= 220) { g_Coins -= 220; g_HasAK47 = true; g_WeaponMode = 4; g_IsReloading = false; SaveProgress(); }
            } else if (btn.id == 21) {
                g_ShopPreviewType = 1;
                if (!g_HasLauncher && g_Coins >= 150) { g_Coins -= 150; g_HasLauncher = true; g_WeaponMode = 2; g_IsReloading = false; SaveProgress(); }
            } else if (btn.id == 22) {
                g_ShopPreviewType = 2;
                if (!g_HasRailgun && g_Coins >= 350) { g_Coins -= 350; g_HasRailgun = true; g_WeaponMode = 3; g_IsReloading = false; SaveProgress(); }
            } else if (btn.id == 23) {
                g_ShopPreviewType = 4;
                if (g_ArmorTier == 0 && g_Coins >= 80) { g_Coins -= 80; g_ArmorTier = 1; g_PlayerArmor = 50.0f; SaveProgress(); }
                else if (g_ArmorTier == 1 && g_Coins >= 180) { g_Coins -= 180; g_ArmorTier = 2; g_PlayerArmor = 100.0f; SaveProgress(); }
            } else if (btn.id == 24) {
                g_ShopPreviewType = 5;
                if (g_Coins >= 50) { g_Coins -= 50; g_GrenadeAmmo += 3; SaveProgress(); }
            } else if (btn.id == 28) {
                if (g_Coins >= 40) { g_Coins -= 40; RefillAllAmmo(); SaveProgress(); }
            } else if (btn.id == 25) {
                if (g_ShopPreviewType > 3) g_ShopPreviewType = 3;
                int nextSkin = (g_SelectedSkin + 1) % 4;
                if (g_UnlockedSkins[nextSkin]) { g_SelectedSkin = nextSkin; SaveProgress(); }
                else if (g_Coins >= 100) { g_Coins -= 100; g_UnlockedSkins[nextSkin] = true; g_SelectedSkin = nextSkin; SaveProgress(); }
            } else if (btn.id == 26) {
                g_AppState = g_PrevState;
            }
            else if (btn.id == 10) { g_MasterVolume += 0.25f; if (g_MasterVolume > 1.05f) g_MasterVolume = 0.0f; }
            else if (btn.id == 11) { g_GraphicsQuality = (g_GraphicsQuality + 1) % 3; }
            else if (btn.id == 12) { g_MouseSens += 0.04f; if (g_MouseSens > 0.32f) g_MouseSens = 0.06f; }
            else if (btn.id == 13) { g_PlayerFOV += 10.0f; if (g_PlayerFOV > 105.0f) g_PlayerFOV = 65.0f; }
            else if (btn.id == 14) { g_AppState = g_PrevState; }
            break;
        }
    }
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CLOSE: case WM_DESTROY: SaveProgress(); g_Running = false; PostQuitMessage(0); return 0;
        case WM_SIZE: g_Width = LOWORD(lParam); g_Height = HIWORD(lParam); return 0;
        case WM_KEYDOWN:
            if (256 > wParam) g_Keys[wParam] = true;
            if (wParam == VK_ESCAPE) {
                g_MouseLeftDown = false;
                if (g_AppState == STATE_PLAYING) {
                    g_AppState = STATE_PAUSE;
                    ShowCursor(TRUE);
                } else if (g_AppState == STATE_PAUSE) {
                    g_AppState = STATE_PLAYING;
                    ShowCursor(FALSE);
                } else if (g_AppState == STATE_SETTINGS || g_AppState == STATE_SHOP) {
                    g_AppState = g_PrevState;
                } else {
                    SaveProgress(); g_Running = false; PostQuitMessage(0);
                }
                return 0;
            }
            if (g_AppState == STATE_PLAYING && !g_PlayerDying) {
                if (wParam == 'R') StartReload();
                if (wParam == 'B') { g_MouseLeftDown = false; g_PrevState = STATE_PAUSE; g_AppState = STATE_SHOP; ShowCursor(TRUE); }
                if (wParam == 'G') ThrowHandGrenade();
                if (wParam == 'M') { g_GameMode = (g_GameMode == 1) ? 2 : 1; LoadCurrentModeWorld(); }
                if (wParam == 'T') g_FastTime = !g_FastTime;
                if (wParam == 'H') InitNetwork(NET_HOST);
                if (wParam == 'J') InitNetwork(NET_CLIENT);
                if (wParam == '1') { g_WeaponMode = 1; g_IsReloading = false; }
                if (wParam == '2' && (g_HasLauncher || g_GameMode == 2)) { g_WeaponMode = 2; g_IsReloading = false; }
                if (wParam == '3' && (g_HasRailgun || g_GameMode == 2)) { g_WeaponMode = 3; g_IsReloading = false; }
                if (wParam == '4' && (g_HasAK47 || g_GameMode == 2)) { g_WeaponMode = 4; g_IsReloading = false; }
                if (wParam == 'Q') g_BuildMaterial = (g_BuildMaterial >= GOLD) ? CONCRETE : (g_BuildMaterial + 1);
                if (g_GameMode == 2) {
                    if (wParam == VK_F1) SpawnStructureAtLook(1);
                    if (wParam == VK_F2) SpawnStructureAtLook(2);
                    if (wParam == VK_F3) SpawnStructureAtLook(3);
                    if (wParam == VK_F4) SpawnStructureAtLook(4);
                    if (wParam == VK_F5) SpawnStructureAtLook(5);
                    if (wParam == VK_F6) SpawnStructureAtLook(6);
                }
            }
            return 0;
        case WM_KEYUP:
            if (256 > wParam) g_Keys[wParam] = false;
            return 0;
        case WM_LBUTTONDOWN:
            g_MouseLeftDown = true;
            if (g_AppState != STATE_PLAYING) HandleMenuClick(LOWORD(lParam), HIWORD(lParam));
            else if (!g_PlayerDying) {
                FireWeapon();
                g_AutoFireCooldown = 0.12f;
            }
            return 0;
        case WM_LBUTTONUP:
            g_MouseLeftDown = false;
            return 0;
        case WM_RBUTTONDOWN:
            if (g_AppState == STATE_PLAYING && !g_PlayerDying) {
                Vec3 eye = {g_PlayerPos.x, g_PlayerPos.y + 1.62f, g_PlayerPos.z};
                RayHit hit = CastVoxelRay(eye, GetForwardVector(), 45.0f);
                if (hit.hit) {
                    int bx = hit.x + hit.nx, by = hit.y + hit.ny, bz = hit.z + hit.nz;
                    if (InBounds(bx, by, bz) && g_World[bx][by][bz] == AIR) {
                        g_World[bx][by][bz] = g_BuildMaterial;
                        g_MeshDirty = true;
                        PlaySynthSound(SND_BUILD);
                        SendNetPacket({3, (float)bx, (float)by, (float)bz, 0, 0, 0, g_BuildMaterial});
                    }
                }
            }
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    LoadProgress();

    WNDCLASSW wc = {0};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = L"BLASTLINEv4FullscreenClass";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassW(&wc);

    g_Width = GetSystemMetrics(SM_CXSCREEN);
    g_Height = GetSystemMetrics(SM_CYSCREEN);

    g_Hwnd = CreateWindowExW(
        0, L"BLASTLINEv4FullscreenClass", L"BLASTLINE v4.0 [Reloads, Ammo & 3D Armory]",
        WS_POPUP | WS_VISIBLE,
        0, 0, g_Width, g_Height,
        NULL, NULL, hInstance, NULL
    );

    HDC hdc = GetDC(g_Hwnd);
    PIXELFORMATDESCRIPTOR pfd = {sizeof(PIXELFORMATDESCRIPTOR), 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32, 0,0,0,0,0,0,0,0,0,0,0,0,0, 24, 8, 0, PFD_MAIN_PLANE, 0, 0, 0, 0};
    SetPixelFormat(hdc, ChoosePixelFormat(hdc, &pfd), &pfd);
    HGLRC hrc = wglCreateContext(hdc);
    wglMakeCurrent(hdc, hrc);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);

    glEnable(GL_FOG);
    float fogColor[4] = {0.05f, 0.09f, 0.16f, 1.0f};
    glFogfv(GL_FOG_COLOR, fogColor);
    glFogi(GL_FOG_MODE, GL_LINEAR);

    GenerateTextureAtlas();
    InitHUDFont(hdc);
    GenerateMegacityLevel(g_CurrentLevel);
    LARGE_INTEGER freq, prevTime, currTime;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&prevTime);

    MSG msg;
    while (g_Running) {
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        if (g_AppState == STATE_PLAYING && !g_PlayerDying && GetForegroundWindow() == g_Hwnd) {
            RECT rect;
            GetClientRect(g_Hwnd, &rect);
            POINT center = {(rect.right - rect.left) / 2, (rect.bottom - rect.top) / 2};
            POINT mousePos;
            GetCursorPos(&mousePos);
            ScreenToClient(g_Hwnd, &mousePos);

            float dx = (float)(mousePos.x - center.x);
            float dy = (float)(mousePos.y - center.y);
            g_Yaw -= dx * g_MouseSens;
            g_Pitch = std::clamp(g_Pitch - dy * g_MouseSens, -89.0f, 89.0f);

            ClientToScreen(g_Hwnd, &center);
            SetCursorPos(center.x, center.y);
        }
        QueryPerformanceCounter(&currTime);
        float dt = std::min(0.05f, (float)(currTime.QuadPart - prevTime.QuadPart) / freq.QuadPart);
        prevTime = currTime;

        UpdatePhysics(dt);
        RenderFrame();
        SwapBuffers(hdc);
    }

    wglMakeCurrent(NULL, NULL);
    wglDeleteContext(hrc);
    ReleaseDC(g_Hwnd, hdc);
    return 0;
}

