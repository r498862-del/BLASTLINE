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

constexpr int WORLD_X = 192;
constexpr int WORLD_Y = 56;
constexpr int WORLD_Z = 192;
constexpr int MAX_LEVELS = 50;
constexpr float PI = 3.14159265359f;

enum BlockType : uint8_t {
    AIR = 0, GROUND = 1, CONCRETE = 2, BRICK = 3, GLASS = 4,
    TNT = 5, GOLD = 6, TRUE_GOLD = 7, WOOD = 8, METAL = 9, NEON = 10, LAMP = 11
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
    int gType; // 0=FRAG, 1=MOLOTOV, 2=FLASHBANG, 3=SMOKE
};

struct EffectZone {
    Vec3 pos;
    int zType; // 1 = Огонь Молотова (3 HP/сек), 2 = Дым (скрывает игрока)
    float radius;
    float life;
    float tickTimer;
};
struct EnemyDrone {
    Vec3 pos, vel;
    float hp;
    float shootCooldown;
    float hoverPhase;
    float spinAngle;
    float tiltAngle;
    bool isFriendly;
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
    float blindTimer;
    int npcClass; // 0=Enemy, 1=Merc Recon (ищет настоящее золото), 2=Merc Heavy (штурмовик)
    bool isFriendly;
    bool alive;
    bool dying;
};

struct Vehicle {
    Vec3 pos, vel;
    float yaw, pitch, roll;
    float stuntPitch, stuntRoll;
    float speedKmh;
    int vType; // 1 = Потужнолёт, 2 = Корова из Rust, 3 = Чёрно-розовый электросамокат (до 100 км/ч)
    bool active;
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

// Вкладки магазина: 0=WEAPONS, 1=BODY KITS, 2=GRENADES, 3=ARMOR, 4=AMMO, 5=MERCENARIES, 6=SKINS
int g_ShopTab = 0;
int g_SelectedShopItem = 0;
int g_LastClickedBtnId = -1;
DWORD g_LastClickTime = 0;
float g_PreviewAngle = 0.0f;

// Меню спавна Garry's Mod в Sandbox (по клавише Q)
bool g_GModSpawnMenuOpen = false;
int g_GModTab = 0; // 0=Blocks, 1=NPCs & Drones, 2=Vehicles
int g_CurrentLevel = 1;
int g_MaxUnlockedLevel = 1;
int g_Coins = 250;

// Оружие: 1=Pistol, 2=AK47, 3=M4A4, 4=M4A1-S, 5=AWP, 6=M32, 7=Railgun, 8=Knife, 9=Grenade in hand
bool g_OwnedWeapons[10] = {false, true, false, false, false, false, false, false, true, true};
int g_RifleLevel = 1;

// Обвесы (Body Kits): 0=None, 1=Holo Sight, 2=Silencer, 3=Extended Mag, 4=Tactical Laser
bool g_OwnedAttachments[5] = {true, false, false, false, false};
int g_EquippedAttachment = 0;

// Гранаты: 0=Frag, 1=Molotov, 2=Flashbang, 3=Smoke
int g_GrenadeCounts[4] = {3, 1, 1, 1};
int g_SelectedGrenade = 0;

// Ножи CS:GO: 0=Butterfly, 1=M9 Bayonet, 2=Flip Knife, 3=Stiletto
bool g_OwnedKnives[4] = {true, false, false, false};
int g_SelectedKnife = 0;
int g_KnifeSkins[4] = {0, 0, 0, 0};

// Броня и наёмники
int g_ArmorTier = 0;
int g_HiredRecons = 0;
int g_HiredHeavies = 0;
int g_HiredDrones = 0;

// Скины оружия: 0..3 классика + 4=Blaze Fire (воксельный огонь), 5=Dragon Lore, 6=Hyper Beast, 7=Asiimov, 8=Fade
int g_SelectedSkin = 0;
bool g_UnlockedSkins[9] = {true, false, false, false, false, false, false, false, false};
int g_ClipAmmo[8]    = {0, 20, 30, 30, 25, 5,  6,  5};
int g_MaxClipAmmo[8] = {0, 20, 30, 30, 25, 5,  6,  5};
int g_ReserveAmmo[8] = {0, 40, 90, 90, 75, 20, 18, 15};
int g_MaxResAmmo[8]  = {0, 40, 90, 90, 75, 20, 18, 15};

bool g_IsReloading = false;
float g_ReloadTimer = 0.0f;
float g_ReloadDuration = 1.2f;
float g_WeaponPitchKick = 0.0f;

float g_InspectAnim = 0.0f;
float g_ThrowAnim = 0.0f;
float g_KnifeSlashAnim = 0.0f;
float g_DrawAnim = 0.0f;
bool g_IsAiming = false;
float g_FlashBlindTimer = 0.0f;
float g_GModScreenShake = 0.0f;
float g_MasterVolume = 0.75f;
int g_GraphicsQuality = 2;
float g_MouseSens = 0.14f;
float g_PlayerFOV = 75.0f;

uint8_t g_World[WORLD_X][WORLD_Y][WORLD_Z];
bool g_Visited[WORLD_X][WORLD_Y][WORLD_Z];
std::vector<Vertex> g_WorldMesh;
bool g_MeshDirty = true;

Vec3 g_TrueGoldPos = {96.0f, 5.0f, 96.0f};
bool g_TrueGoldFound = false;
bool g_LevelCleared = false;
float g_LevelClearTimer = 0.0f;
int g_LastRewardCoins = 0;

std::vector<Debris> g_Debris;
std::vector<Grenade> g_Grenades;
std::vector<EffectZone> g_Zones;
std::vector<EnemyDrone> g_Drones;
std::vector<GroundNPC> g_NPCs;
std::vector<LaserBeam> g_Lasers;
std::vector<Vehicle> g_Vehicles;
int g_MountedVehicleIdx = -1;
GLuint g_AtlasTex = 0;
GLuint g_FontBase = 0;
float g_MenuCamAngle = 0.0f;
float g_MenuSlide = 0.0f;

Vec3 g_PlayerPos = {96.0f, 12.0f, 12.0f};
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
bool g_ThirdPerson = false;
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

Vec3 g_RemotePos = {98.0f, 12.0f, 12.0f};
float g_RemoteYaw = 0.0f;
float g_RemotePitch = 0.0f;
int g_RemoteWeapon = 1;

HWND g_Hwnd = NULL;
int g_Width = 1920, g_Height = 1080;
bool g_Running = true;
std::string GetSaveFilePath() {
    char exePath[MAX_PATH] = {0};
    GetModuleFileNameA(NULL, exePath, MAX_PATH);
    std::string dir(exePath);
    size_t pos = dir.find_last_of("\\/");
    if (pos != std::string::npos) dir = dir.substr(0, pos + 1);
    return dir + "save.dat";
}

void SaveProgress() {
    std::ofstream out(GetSaveFilePath(), std::ios::trunc);
    if (!out.is_open()) return;
    out << g_CurrentLevel << " " << g_MaxUnlockedLevel << " " << g_Coins << " "
        << g_RifleLevel << " " << g_ArmorTier << " " << g_SelectedSkin << " "
        << g_SelectedKnife << " " << g_EquippedAttachment << " "
        << g_HiredRecons << " " << g_HiredHeavies << " " << g_HiredDrones << "\n";
    for (int i = 0; 10 > i; ++i) out << (g_OwnedWeapons[i] ? 1 : 0) << " ";
    out << "\n";
    for (int i = 0; 5 > i; ++i) out << (g_OwnedAttachments[i] ? 1 : 0) << " ";
    out << "\n";
    for (int i = 0; 4 > i; ++i) out << g_GrenadeCounts[i] << " ";
    out << "\n";
    for (int i = 0; 4 > i; ++i) out << (g_OwnedKnives[i] ? 1 : 0) << " " << g_KnifeSkins[i] << " ";
    out << "\n";
    for (int i = 0; 9 > i; ++i) out << (g_UnlockedSkins[i] ? 1 : 0) << " ";
    out << "\n";
    out.flush();
}

void LoadProgress() {
    std::ifstream in(GetSaveFilePath());
    if (!in.is_open()) return;
    if (in >> g_CurrentLevel >> g_MaxUnlockedLevel >> g_Coins >> g_RifleLevel
           >> g_ArmorTier >> g_SelectedSkin >> g_SelectedKnife >> g_EquippedAttachment
           >> g_HiredRecons >> g_HiredHeavies >> g_HiredDrones) {
        g_CurrentLevel = std::clamp(g_CurrentLevel, 1, MAX_LEVELS);
        g_MaxUnlockedLevel = std::clamp(g_MaxUnlockedLevel, 1, MAX_LEVELS);
        for (int i = 0; 10 > i; ++i) { int v = 0; if (in >> v) g_OwnedWeapons[i] = (v != 0); }
        g_OwnedWeapons[1] = true; g_OwnedWeapons[8] = true; g_OwnedWeapons[9] = true;
        for (int i = 0; 5 > i; ++i) { int v = 0; if (in >> v) g_OwnedAttachments[i] = (v != 0); }
        for (int i = 0; 4 > i; ++i) { int v = 0; if (in >> v) g_GrenadeCounts[i] = v; }
        for (int i = 0; 4 > i; ++i) { int o = 0, s = 0; if (in >> o >> s) { g_OwnedKnives[i] = (o != 0); g_KnifeSkins[i] = s; } }
        g_OwnedKnives[0] = true;
        for (int i = 0; 9 > i; ++i) { int v = 0; if (in >> v) g_UnlockedSkins[i] = (v != 0); }
        g_UnlockedSkins[0] = true;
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
    SND_PISTOL, SND_AK47, SND_M4, SND_AWP, SND_GRENADE, SND_RAILGUN, SND_KNIFE,
    SND_EXPLOSION, SND_BUILD, SND_HIT, SND_EMPTY, SND_CLICK, SND_RELOAD, SND_FLASH, SND_FIRE
};

void ApplyMasterVolume() {
    WORD vol16 = (WORD)(std::clamp(g_MasterVolume, 0.0f, 1.0f) * 65535.0f);
    DWORD stereoVol = MAKELONG(vol16, vol16);
    waveOutSetVolume(NULL, stereoVol);
    int mciVol = (int)(g_MasterVolume * 1000.0f);
    for (int ch = 0; 32 > ch; ++ch) {
        char cmd[128];
        snprintf(cmd, sizeof(cmd), "setaudio ch_%d volume to %d", ch, mciVol);
        mciSendStringA(cmd, NULL, 0, NULL);
    }
}

void PlayWavChannel(const char* path) {
    static int s_Channel = 0;
    int ch = (s_Channel++) % 32;
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "close ch_%d", ch);
    mciSendStringA(cmd, NULL, 0, NULL);
    snprintf(cmd, sizeof(cmd), "open \"%s\" type waveaudio alias ch_%d", path, ch);
    if (mciSendStringA(cmd, NULL, 0, NULL) == 0) {
        int mciVol = (int)(g_MasterVolume * 1000.0f);
        snprintf(cmd, sizeof(cmd), "setaudio ch_%d volume to %d", ch, mciVol);
        mciSendStringA(cmd, NULL, 0, NULL);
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
    else if (type == SND_M4) wavPath = "sounds\\m4.wav";
    else if (type == SND_AWP) wavPath = "sounds\\awp.wav";
    else if (type == SND_GRENADE) wavPath = "sounds\\grenade.wav";
    else if (type == SND_RAILGUN) wavPath = "sounds\\railgun.wav";
    else if (type == SND_KNIFE) wavPath = "sounds\\knife.wav";
    else if (type == SND_EXPLOSION) wavPath = "sounds\\explosion.wav";
    else if (type == SND_BUILD) wavPath = "sounds\\build.wav";
    else if (type == SND_HIT) wavPath = "sounds\\hit.wav";
    else if (type == SND_EMPTY) wavPath = "sounds\\empty.wav";
    else if (type == SND_CLICK) wavPath = "sounds\\click.wav";
    else if (type == SND_RELOAD) wavPath = "sounds\\reload.wav";
    else if (type == SND_FLASH) wavPath = "sounds\\flash.wav";
    else if (type == SND_FIRE) wavPath = "sounds\\molotov.wav";

    if (wavPath && GetFileAttributesA(wavPath) != INVALID_FILE_ATTRIBUTES) {
        PlayWavChannel(wavPath);
        return;
    }

    std::thread([type, vol]() {
        const int sampleRate = 22050;
        float duration = (type == SND_EXPLOSION || type == SND_AWP || type == SND_FLASH) ? 0.65f : 0.18f;
        int numSamples = (int)(sampleRate * duration);
        std::vector<int16_t> buffer(numSamples);
        std::mt19937 rng((unsigned int)GetTickCount());
        std::uniform_real_distribution<float> noise(-1.0f, 1.0f);
        float phase = 0.0f;

        for (int i = 0; numSamples > i; ++i) {
            float t = (float)i / sampleRate;
            float prog = (float)i / numSamples;
            float env = std::pow(1.0f - prog, 1.8f);
            float baseF = (type == SND_AWP) ? 90.0f : ((type == SND_AK47) ? 145.0f : ((type == SND_M4) ? 210.0f : 320.0f));
            if (type == SND_FLASH) baseF = 2400.0f;
            float freq = baseF * std::exp(-t * 18.0f) + 45.0f;
            phase += 2.0f * PI * freq / sampleRate;
            float s = (type == SND_FLASH) ? std::sin(phase) * env : (std::sin(phase) * 0.6f + noise(rng) * 0.4f) * env;
            buffer[i] = (int16_t)(std::clamp(s * vol, -1.0f, 1.0f) * 24000.0f);
        }

        std::vector<uint8_t> wav(44 + numSamples * 2);
        uint32_t dataSize = numSamples * 2, fileSize = 36 + dataSize, fmtSize = 16, byteRate = sampleRate * 2;
        uint16_t audioFmt = 1, numCh = 1, blockAlign = 2, bitsPerSample = 16;
        memcpy(&wav[0], "RIFF", 4); memcpy(&wav[4], &fileSize, 4); memcpy(&wav[8], "WAVEfmt ", 8);
        memcpy(&wav[16], &fmtSize, 4); memcpy(&wav[20], &audioFmt, 2); memcpy(&wav[22], &numCh, 2);
        memcpy(&wav[24], &sampleRate, 4); memcpy(&wav[28], &byteRate, 4); memcpy(&wav[32], &blockAlign, 2);
        memcpy(&wav[34], &bitsPerSample, 2); memcpy(&wav[36], "data", 4); memcpy(&wav[40], &dataSize, 4);
        memcpy(&wav[44], buffer.data(), dataSize);

        static int s_SynthSlot = 0;
        char tempFile[64];
        snprintf(tempFile, sizeof(tempFile), "tmp_snd_%d.wav", (s_SynthSlot++) % 16);
        std::ofstream f(tempFile, std::ios::binary);
        if (f.is_open()) { f.write((const char*)wav.data(), wav.size()); f.close(); PlayWavChannel(tempFile); }
    }).detach();
}
void GenerateTextureAtlas() {
    const int W = 1024, H = 64, TILE = 64;
    std::vector<uint8_t> pixels(W * H * 3, 0);

    auto setPx = [&](int tx, int px, int py, uint8_t r, uint8_t g, uint8_t b) {
        int idx = ((py * W) + (tx * TILE + px)) * 3;
        pixels[idx] = r; pixels[idx + 1] = g; pixels[idx + 2] = b;
    };

    for (int y = 0; TILE > y; ++y) {
        for (int x = 0; TILE > x; ++x) {
            uint32_t hash = (((uint32_t)x * 374761393u + (uint32_t)y * 668265263u) ^ ((uint32_t)x * (uint32_t)y)) & 31u;
            int n = (int)hash - 16;

            int relief = (int)(std::sin(x * 0.35f) * 8.0f + std::cos(y * 0.35f) * 8.0f) + n / 2;
            bool crack = ((x + y * 2) % 29 == 0 && (x % 3 != 0));
            if (crack) setPx(1, x, y, 22, 28, 38);
            else setPx(1, x, y, std::clamp(44 + relief, 20, 85), std::clamp(52 + relief, 25, 95), std::clamp(64 + relief, 30, 110));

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
            if (gBorder) setPx(6, x, y, 160, 115, 20);
            else setPx(6, x, y, 215, std::clamp(175 + n, 130, 215), 35);

            bool tgSparkle = (4 > std::abs((x + y) - 48) || 3 > std::abs((x - y) + 14) || ((x % 16 == 8) && (y % 16 == 8)));
            bool tgFrame = (3 > x || x > 60 || 3 > y || y > 60);
            if (tgFrame) setPx(7, x, y, 255, 140, 0);
            else if (tgSparkle) setPx(7, x, y, 255, 255, 220);
            else setPx(7, x, y, 255, std::clamp(215 + n, 185, 255), std::clamp(45 + n, 15, 95));

            int grain = (int)(std::sin(y * 0.6f + std::sin(x * 0.2f) * 2.0f) * 14.0f);
            setPx(8, x, y, std::clamp(135 + grain, 75, 180), std::clamp(82 + grain / 2, 45, 120), std::clamp(42 + grain / 3, 20, 70));

            bool mPlate = (x % 32 == 0 || y % 32 == 0);
            setPx(9, x, y, mPlate ? 55 : 95 + n / 2, mPlate ? 62 : 105 + n / 2, mPlate ? 72 : 118 + n / 2);

            bool nCore = (x > 10 && 54 > x && y > 10 && 54 > y);
            setPx(10, x, y, nCore ? 255 : 40, nCore ? 60 : 20, nCore ? 190 : 80);

            bool lEdge = (4 > x || x > 59 || 4 > y || y > 59);
            setPx(11, x, y, lEdge ? 120 : 250, lEdge ? 125 : 250, lEdge ? 135 : 235);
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
        case GROUND: return "ASPHALT"; case CONCRETE: return "CONCRETE"; case BRICK: return "BRICK";
        case GLASS: return "GLASS"; case TNT: return "TNT"; case GOLD: return "GOLD INGOT";
        case TRUE_GOLD: return "TRUE GOLD"; case WOOD: return "OAK WOOD"; case METAL: return "STEEL METAL";
        case NEON: return "PINK NEON"; case LAMP: return "CEILING LAMP";
        default: return "BLOCK";
    }
}

const char* GetWeaponName(int m) {
    switch (m) {
        case 1: return "[1] TACTICAL PISTOL";
        case 2: return "[2] KALASHNIKOV AK-47";
        case 3: return "[3] M4A4 CARBINE";
        case 4: return "[4] M4A1-S SILENCED";
        case 5: return "[5] AWP SNIPER RIFLE";
        case 6: return "[6] M32 LAUNCHER";
        case 7: return "[7] RAILGUN PIERCER";
        case 8: {
            if (g_SelectedKnife == 0) return "[8] BUTTERFLY KNIFE";
            if (g_SelectedKnife == 1) return "[8] M9 BAYONET";
            if (g_SelectedKnife == 2) return "[8] FLIP KNIFE";
            return "[8] STILETTO KNIFE";
        }
        case 9: {
            if (g_SelectedGrenade == 0) return "[9] FRAG GRENADE";
            if (g_SelectedGrenade == 1) return "[9] MOLOTOV COCKTAIL";
            if (g_SelectedGrenade == 2) return "[9] FLASHBANG";
            return "[9] SMOKE GRENADE";
        }
        default: return "WEAPON";
    }
}

const char* GetSkinName(int s) {
    switch (s) {
        case 0: return "STANDARD STEEL";
        case 1: return "CRIMSON FURY";
        case 2: return "CYBER NEON";
        case 3: return "ROYAL GOLD";
        case 4: return "BLAZE FIRE (VOXEL FLAME)";
        case 5: return "DRAGON LORE";
        case 6: return "HYPER BEAST";
        case 7: return "ASIIMOV WHITE/ORANGE";
        case 8: return "CS:GO FADE GRADIENT";
        default: return "STEEL";
    }
}

Color3 GetWeaponSkinColor(int skinId) {
    switch (skinId) {
        case 1: return {0.82f, 0.14f, 0.18f};
        case 2: return {0.08f, 0.85f, 0.95f};
        case 3: return {0.96f, 0.76f, 0.14f};
        case 4: return {0.98f, 0.34f, 0.05f};
        case 5: return {0.85f, 0.65f, 0.12f};
        case 6: return {0.65f, 0.15f, 0.88f};
        case 7: return {0.95f, 0.95f, 0.97f};
        case 8: return {0.95f, 0.32f, 0.72f};
        default: return {0.26f, 0.30f, 0.38f};
    }
}

Color3 GetKnifeSkinColor(int kSkin) {
    switch (kSkin) {
        case 1: return {0.95f, 0.35f, 0.75f};
        case 2: return {0.85f, 0.08f, 0.22f};
        case 3: return {0.96f, 0.78f, 0.15f};
        default: return {0.68f, 0.72f, 0.78f};
    }
}
Color3 GetDebrisColor(uint8_t type) {
    switch (type) {
        case GROUND:    return {0.20f, 0.24f, 0.30f};
        case CONCRETE:  return {0.56f, 0.60f, 0.66f};
        case BRICK:     return {0.75f, 0.28f, 0.20f};
        case GLASS:     return {0.45f, 0.85f, 0.98f};
        case TNT:       return {0.95f, 0.16f, 0.16f};
        case GOLD:      return {0.85f, 0.68f, 0.15f};
        case TRUE_GOLD: return {1.00f, 0.88f, 0.20f};
        case WOOD:      return {0.55f, 0.32f, 0.15f};
        case METAL:     return {0.40f, 0.45f, 0.52f};
        case NEON:      return {1.00f, 0.25f, 0.75f};
        case LAMP:      return {0.98f, 0.98f, 0.90f};
        default:        return {0.6f, 0.6f, 0.6f};
    }
}

inline bool InBounds(int x, int y, int z) {
    return x >= 0 && WORLD_X > x && y >= 0 && WORLD_Y > y && z >= 0 && WORLD_Z > z;
}

inline uint8_t GetVoxel(int x, int y, int z) {
    return InBounds(x, y, z) ? g_World[x][y][z] : AIR;
}

void RefillAllAmmo() {
    int bonus = g_OwnedAttachments[3] ? 10 : 0;
    for (int w = 1; 7 >= w; ++w) {
        int cap = g_MaxClipAmmo[w] + ((w <= 4) ? bonus : 0);
        g_ClipAmmo[w] = cap;
        g_ReserveAmmo[w] = g_MaxResAmmo[w] + ((w <= 4) ? bonus * 3 : 0);
    }
    g_IsReloading = false;
    g_ReloadTimer = 0.0f;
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
                if (t != AIR && t != TRUE_GOLD && !g_Visited[x][y][z]) {
                    if (maxDebris > g_Debris.size()) {
                        g_Debris.push_back({{x + 0.5f, y + 0.5f, z + 0.5f}, {drift(rng), -1.8f, drift(rng)}, GetDebrisColor(t), 0.72f, 2.6f});
                    }
                    g_World[x][y][z] = AIR;
                    g_MeshDirty = true;
                }
            }
        }
    }
}
void SpawnLevelWave(int droneCount, int enemyNpcCount, int levelNum) {
    static std::mt19937 rng((unsigned int)GetTickCount() + levelNum * 17);
    std::uniform_real_distribution<float> distPos(24.0f, 168.0f);
    std::uniform_real_distribution<float> distH(16.0f, 28.0f);
    std::uniform_real_distribution<float> distPhase(0.0f, 6.28f);

    float enemyHP = 85.0f + (levelNum - 1) * 5.0f;
    float droneHP = 95.0f + (levelNum - 1) * 6.0f;

    for (int i = 0; droneCount > i; ++i) {
        g_Drones.push_back({{distPos(rng), distH(rng), distPos(rng)}, {0, 0, 0}, droneHP, 1.4f + i * 0.2f, distPhase(rng), 0, 0, false, true, false, 0});
    }
    for (int i = 0; enemyNpcCount > i; ++i) {
        g_NPCs.push_back({{distPos(rng), 3.0f, distPos(rng)}, {0, 0, 0}, distPhase(rng) * 57.0f, enemyHP, 1.1f + i * 0.15f, distPhase(rng), 0, 0, 0, 0, 0, false, true, false});
    }

    for (int i = 0; g_HiredRecons > i; ++i) {
        g_NPCs.push_back({{92.0f + i * 2.0f, 3.0f, 16.0f}, {0, 0, 0}, 0, 140.0f, 0.9f, 0, 0, 0, 0, 0, 1, true, true, false});
    }
    for (int i = 0; g_HiredHeavies > i; ++i) {
        g_NPCs.push_back({{98.0f + i * 2.0f, 3.0f, 16.0f}, {0, 0, 0}, 0, 220.0f, 0.7f, 0, 0, 0, 0, 0, 2, true, true, false});
    }
    for (int i = 0; g_HiredDrones > i; ++i) {
        g_Drones.push_back({{95.0f + i * 3.0f, 14.0f, 16.0f}, {0, 0, 0}, 160.0f, 1.0f, 0, 0, 0, true, true, false, 0});
    }
}
void BuildDecoratedHouse(int sx, int sz, int w, int d, int h, int levelNum) {
    int wearChance = std::min(28, (levelNum - 1) / 2);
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
                else if (y == h || y == 1) g_World[x][y][z] = CONCRETE;
                else g_World[x][y][z] = BRICK;
            }
        }
    }
    if (InBounds(sx + w / 2, 1, sz + d / 2)) g_World[sx + w / 2][1][sz + d / 2] = WOOD;
    if (InBounds(sx + w / 2 + 1, 1, sz + d / 2)) g_World[sx + w / 2 + 1][1][sz + d / 2] = WOOD;
    if (InBounds(sx + 2, 1, sz + d - 3)) g_World[sx + 2][1][sz + d - 3] = GOLD;
    if (InBounds(sx + w - 3, 1, sz + 2)) g_World[sx + w - 3][1][sz + 2] = TNT;
    if (InBounds(sx + w / 2, h - 1, sz + d / 2)) g_World[sx + w / 2][h - 1][sz + d / 2] = LAMP;
}

void BuildOfficeSkyscraper(int cx, int cz, int rad, int h, int levelNum) {
    int actualH = std::max(16, h - (levelNum - 1) / 3);
    for (int y = 1; actualH >= y; ++y) {
        bool isFloor = (y % 5 == 0 || y == actualH);
        for (int dx = -rad; rad >= dx; ++dx) {
            for (int dz = -rad; rad >= dz; ++dz) {
                int x = cx + dx, z = cz + dz;
                if (!InBounds(x, y, z)) continue;
                bool wall = (std::abs(dx) == rad || std::abs(dz) == rad);
                bool isCorner = (std::abs(dx) == rad && std::abs(dz) == rad);

                if (wall) {
                    if (dx == 0 && dz == -rad && 3 >= y) continue; // Вход в небоскрёб
                    g_World[x][y][z] = (isCorner || isFloor) ? CONCRETE : GLASS;
                } else if (std::abs(dx) <= 1 && std::abs(dz) <= 1 && actualH > y) {
                    // Спиральная лестница на всех этажах (от y=1 до крыши)
                    int step = y % 5;
                    if ((step == 1 && dx == -1 && dz == 0) ||
                        (step == 2 && dx == 0  && dz == 1) ||
                        (step == 3 && dx == 1  && dz == 0) ||
                        (step == 4 && dx == 0  && dz == -1) ||
                        (step == 0 && dx == -1 && dz == -1)) {
                        g_World[x][y][z] = WOOD;
                    }
                } else if (isFloor) {
                    g_World[x][y][z] = CONCRETE; // Бетонный пол этажа
                } else if ((y - 1) % 5 == 0) {
                    // Офисные столы и бочки TNT
                    if ((dx == -2 || dx == 2) && (dz == -2 || dz == 2)) g_World[x][y][z] = WOOD;
                    if (dx == 0 && dz == 0 && y % 10 == 1) g_World[x][y][z] = TNT;
                } else if ((y - 3) % 5 == 0 && dx == 0 && dz == 0) {
                    g_World[x][y][z] = LAMP; // Потолочный светильник
                }
            }
        }
    }
}

void BuildHangar(int sx, int sz, int w, int d, int h) {
    for (int y = 1; h >= y; ++y) {
        for (int x = sx; sx + w > x; ++x) {
            for (int z = sz; sz + d > z; ++z) {
                if (!InBounds(x, y, z)) continue;
                bool sideWall = (x == sx || x == sx + w - 1);
                bool roof = (y == h);
                if (sideWall || roof) g_World[x][y][z] = METAL;
            }
        }
    }
    if (InBounds(sx + w / 2, h - 1, sz + d / 2)) g_World[sx + w / 2][h - 1][sz + d / 2] = NEON;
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

void PlaceTrueGoldBlock(int levelNum) {
    static std::mt19937 rng((unsigned int)GetTickCount() + levelNum * 97);
    Vec3 spots[8] = {
        {32.0f, 1.0f, 44.0f}, {72.0f, 1.0f, 38.0f}, {135.0f, 1.0f, 48.0f},
        {64.0f, 11.0f, 92.0f}, {124.0f, 16.0f, 92.0f}, {96.0f, 21.0f, 142.0f},
        {42.0f, 1.0f, 138.0f}, {150.0f, 1.0f, 136.0f}
    };
    std::uniform_int_distribution<int> pick(0, 7);
    Vec3 chosen = spots[pick(rng)];
    int gx = (int)chosen.x, gy = (int)chosen.y, gz = (int)chosen.z;
    for (int y = gy - 1; y >= 1; --y) {
        if (InBounds(gx, y, gz) && g_World[gx][y][gz] == AIR) g_World[gx][y][gz] = CONCRETE;
    }
    if (InBounds(gx, gy, gz)) {
        g_World[gx][gy][gz] = TRUE_GOLD;
        g_TrueGoldPos = {gx + 0.5f, gy + 0.5f, gz + 0.5f};
    }
    g_TrueGoldFound = false;
}
void GenerateMegacityLevel(int levelNum) {
    memset(g_World, AIR, sizeof(g_World));
    g_Drones.clear(); g_NPCs.clear(); g_Lasers.clear();
    g_Grenades.clear(); g_Debris.clear(); g_Zones.clear(); g_Vehicles.clear();
    g_MountedVehicleIdx = -1;
    g_LevelCleared = false; g_LevelClearTimer = 0.0f;

    g_PlayerMaxHP = std::max(45.0f, 100.0f - (float)(levelNum - 1) * 1.1f);
    g_PlayerHP = g_PlayerMaxHP;
    g_PlayerArmor = (g_ArmorTier == 1) ? 50.0f : ((g_ArmorTier == 2) ? 100.0f : ((g_ArmorTier == 3) ? 150.0f : 0.0f));
    g_PlayerPos = {96.0f, 12.0f, 12.0f};
    g_PlayerDying = false;
    RefillAllAmmo();

    for (int x = 0; WORLD_X > x; ++x)
        for (int z = 0; WORLD_Z > z; ++z)
            g_World[x][0][z] = GROUND;

    int shift = (levelNum * 3) % 12;
    BuildDecoratedHouse(26 + shift, 38, 13, 13, 8, levelNum);
    BuildDecoratedHouse(66, 32 + shift / 2, 14, 12, 9, levelNum);
    BuildDecoratedHouse(128 - shift, 42, 13, 13, 8, levelNum);
    BuildDecoratedHouse(36, 132 - shift / 2, 14, 12, 9, levelNum);
    BuildDecoratedHouse(144, 130, 14, 14, 8, levelNum);

    BuildOfficeSkyscraper(64, 92, 5, 36, levelNum);
    BuildOfficeSkyscraper(124, 92, 5, 32, levelNum);
    BuildOfficeSkyscraper(96, 142, 6, 40, levelNum);
    BuildOfficeSkyscraper(96, 62, 4, 26, levelNum);

    BuildHangar(24, 84, 16, 22, 9);
    BuildHangar(152, 84, 16, 22, 9);

    BuildBridge(70, 90, 48, 15);
    BuildBridge(42, 56, 22, 7);

    PlaceTrueGoldBlock(levelNum);

    int droneCount = 2 + (levelNum - 1) / 3;
    int enemyCount = 8 + (levelNum - 1) / 2;
    SpawnLevelWave(droneCount, enemyCount, levelNum);

    CheckStructuralIntegrity();
    g_MeshDirty = true;
}

void GenerateSandbox() {
    memset(g_World, AIR, sizeof(g_World));
    g_Drones.clear(); g_NPCs.clear(); g_Lasers.clear();
    g_Grenades.clear(); g_Debris.clear(); g_Zones.clear(); g_Vehicles.clear();
    g_MountedVehicleIdx = -1;
    g_LevelCleared = false;
    g_PlayerMaxHP = 100.0f; g_PlayerHP = 100.0f;
    g_PlayerArmor = (g_ArmorTier == 1) ? 50.0f : ((g_ArmorTier == 2) ? 100.0f : ((g_ArmorTier == 3) ? 150.0f : 0.0f));
    g_PlayerPos = {96.0f, 12.0f, 12.0f};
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
    g_WorldMesh.reserve(650000);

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
        const float tileW = 1.0f / 16.0f;
    const float eps = 0.0005f;

    for (int x = 0; WORLD_X > x; ++x) {
        for (int y = 0; WORLD_Y > y; ++y) {
            for (int z = 0; WORLD_Z > z; ++z) {
                uint8_t t = g_World[x][y][z];
                if (t == AIR) continue;
                float u0 = t * tileW + eps;
                float u1 = (t + 1) * tileW - eps;

                for (int f = 0; 6 > f; ++f) {
                    if (GetVoxel(x + faces[f].nx, y + faces[f].ny, z + faces[f].nz) != AIR) continue;
                    float sh = (t == TRUE_GOLD || t == LAMP || t == NEON) ? 1.15f : faces[f].shade;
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
                if (t == AIR || t == TRUE_GOLD) continue;
                float dx = (x + 0.5f) - center.x;
                float dy = (y + 0.5f) - center.y;
                float dz = (z + 0.5f) - center.z;
                if (radius * radius >= dx * dx + dy * dy + dz * dz) {
                    if (t == TNT) chainTnt.push_back({(float)x + 0.5f, (float)y + 0.5f, (float)z + 0.5f});
                    if (maxDebris > g_Debris.size()) {
                        g_Debris.push_back({{x + 0.5f, y + 0.5f, z + 0.5f}, {distVel(rng) + dx * 2.5f, distUp(rng) + dy * 1.6f, distVel(rng) + dz * 2.5f}, GetDebrisColor(t), 0.34f, 1.9f});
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
            if (0.0f >= d.hp) { d.dying = true; d.deathTimer = 2.6f; d.vel = {distVel(rng) * 0.4f, 3.0f, distVel(rng) * 0.4f}; if (g_AppState == STATE_PLAYING && !d.isFriendly) g_Kills++; }
        }
    }

    for (auto& n : g_NPCs) {
        if (!n.alive || n.dying) continue;
        Vec3 diff = n.pos - center;
        float dist = std::sqrt(diff.x * diff.x + diff.y * diff.y + diff.z * diff.z);
        if ((radius + 2.2f) >= dist) {
            n.hp -= 130.0f;
            if (0.0f >= n.hp) { n.dying = true; n.deathTimer = 4.5f; if (g_AppState == STATE_PLAYING && !n.isFriendly) g_Kills++; }
        }
    }

    for (const auto& tntPos : chainTnt) ExplodeInternal(tntPos, 5.2f);
}

void ExplodeAt(Vec3 center, float radius, bool fromNet = false) {
    PlaySynthSound(SND_EXPLOSION);
    g_GModScreenShake = 0.45f;
    ExplodeInternal(center, radius);
    CheckStructuralIntegrity();
    if (!fromNet) SendNetPacket({2, center.x, center.y, center.z, 0, 0, radius, 0});
}
struct RayHit {
    bool hit = false;
    int x = 0, y = 0, z = 0;
    int nx = 0, ny = 0, nz = 0;
    float dist = 0.0f;
};

RayHit CastVoxelRay(Vec3 origin, Vec3 dir, float maxDist) {
    RayHit res;
    int x = (int)std::floor(origin.x), y = (int)std::floor(origin.y), z = (int)std::floor(origin.z);
    int stepX = (dir.x > 0) ? 1 : -1, stepY = (dir.y > 0) ? 1 : -1, stepZ = (dir.z > 0) ? 1 : -1;
    float tDeltaX = (dir.x != 0.0f) ? std::abs(1.0f / dir.x) : 1e30f;
    float tDeltaY = (dir.y != 0.0f) ? std::abs(1.0f / dir.y) : 1e30f;
    float tDeltaZ = (dir.z != 0.0f) ? std::abs(1.0f / dir.z) : 1e30f;
    float tMaxX = (dir.x > 0) ? (x + 1.0f - origin.x) * tDeltaX : (origin.x - x) * tDeltaX;
    float tMaxY = (dir.y > 0) ? (y + 1.0f - origin.y) * tDeltaY : (origin.y - y) * tDeltaY;
    float tMaxZ = (dir.z > 0) ? (z + 1.0f - origin.z) * tDeltaZ : (origin.z - z) * tDeltaZ;

    float dist = 0.0f;
    while (maxDist >= dist) {
        if (GetVoxel(x, y, z) != AIR) { res.hit = true; res.x = x; res.y = y; res.z = z; res.dist = dist; return res; }
        if (tMaxY > tMaxX) {
            if (tMaxZ > tMaxX) { dist = tMaxX; x += stepX; tMaxX += tDeltaX; res.nx = -stepX; res.ny = 0; res.nz = 0; }
            else { dist = tMaxZ; z += stepZ; tMaxZ += tDeltaZ; res.nx = 0; res.ny = 0; res.nz = -stepZ; }
        } else {
            if (tMaxZ > tMaxY) { dist = tMaxY; y += stepY; tMaxY += tDeltaY; res.nx = 0; res.ny = -stepY; res.nz = 0; }
            else { dist = tMaxZ; z += stepZ; tMaxZ += tDeltaZ; res.nx = 0; res.ny = 0; res.nz = -stepZ; }
        }
    }
    return res;
}

Vec3 GetForwardVector() {
    float radYaw = g_Yaw * PI / 180.0f;
    float radPitch = g_Pitch * PI / 180.0f;
    return {std::sin(radYaw) * std::cos(radPitch), std::sin(radPitch), std::cos(radYaw) * std::cos(radPitch)};
}
void DetonateSpecialGrenade(Vec3 pos, int gType) {
    if (gType == 0) {
        ExplodeAt(pos, 4.6f, false);
    } else if (gType == 1) {
        PlaySynthSound(SND_FIRE);
        g_Zones.push_back({pos, 1, 5.5f, 8.0f, 0.0f});
    } else if (gType == 2) {
        PlaySynthSound(SND_FLASH);
        Vec3 flashPos = {pos.x, pos.y + 0.35f, pos.z};
        for (auto& n : g_NPCs) {
            if (!n.alive || n.dying || n.isFriendly) continue;
            Vec3 diff = n.pos - flashPos;
            if (26.0f * 26.0f >= diff.x * diff.x + diff.y * diff.y + diff.z * diff.z) n.blindTimer = 4.5f;
        }
        Vec3 eye = {g_PlayerPos.x, g_PlayerPos.y + 1.62f, g_PlayerPos.z};
        Vec3 toFlash = flashPos - eye;
        float dist = std::sqrt(toFlash.x * toFlash.x + toFlash.y * toFlash.y + toFlash.z * toFlash.z);
        if (35.0f > dist && dist > 0.1f) {
            Vec3 dirToF = toFlash * (1.0f / dist);
            Vec3 fwd = GetForwardVector();
            float dot = fwd.x * dirToF.x + fwd.y * dirToF.y + fwd.z * dirToF.z;
            RayHit wall = CastVoxelRay(eye, dirToF, dist);
            // Если стены нет или луч дошёл до самой точки взрыва гранаты — слепим на 3.4 сек!
            if ((!wall.hit || wall.dist >= dist - 0.85f) && dot > 0.15f) {
                g_FlashBlindTimer = 3.4f;
            }
        }
    } else if (gType == 3) {
        PlaySynthSound(SND_BUILD);
        g_Zones.push_back({pos, 2, 6.2f, 14.0f, 0.0f});
    }
}
void SpawnGModEntity(int category, int itemId) {
    Vec3 eye = {g_PlayerPos.x, g_PlayerPos.y + 1.62f, g_PlayerPos.z};
    Vec3 dir = GetForwardVector();
    RayHit hit = CastVoxelRay(eye, dir, 60.0f);

    Vec3 spawnP = hit.hit ? Vec3{(float)(hit.x + hit.nx), (float)(hit.y + hit.ny), (float)(hit.z + hit.nz)}
                          : Vec3{eye.x + dir.x * 8.0f, std::max(1.0f, eye.y + dir.y * 8.0f), eye.z + dir.z * 8.0f};
    spawnP.x = std::clamp(spawnP.x, 4.0f, (float)(WORLD_X - 5));
    spawnP.z = std::clamp(spawnP.z, 4.0f, (float)(WORLD_Z - 5));

    if (category == 0) {
        int bx = (int)std::floor(spawnP.x), by = (int)std::floor(spawnP.y), bz = (int)std::floor(spawnP.z);
        if (InBounds(bx, by, bz)) { g_World[bx][by][bz] = (uint8_t)itemId; g_MeshDirty = true; }
    } else if (category == 1) {
        if (itemId == 1) g_NPCs.push_back({spawnP, {0,0,0}, 0, 100.0f, 1.0f, 0,0,0,0,0, 0, false, true, false}); // Враг
        else if (itemId == 2) g_NPCs.push_back({spawnP, {0,0,0}, 0, 160.0f, 0.8f, 0,0,0,0,0, 1, true, true, false}); // Союзник-разведчик
        else if (itemId == 3) g_NPCs.push_back({spawnP, {0,0,0}, 0, 220.0f, 0.7f, 0,0,0,0,0, 2, true, true, false}); // Союзник-штурмовик
        else if (itemId == 4) g_Drones.push_back({{spawnP.x, spawnP.y + 6.0f, spawnP.z}, {0,0,0}, 100.0f, 1.2f, 0,0,0, false, true, false, 0}); // Вражеский дрон
        else if (itemId == 5) g_Drones.push_back({{spawnP.x, spawnP.y + 6.0f, spawnP.z}, {0,0,0}, 160.0f, 1.0f, 0,0,0, true, true, false, 0}); // Союзный дрон
    } else if (category == 2) {
        g_Vehicles.push_back({{spawnP.x, spawnP.y + 1.0f, spawnP.z}, {0,0,0}, g_Yaw, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, itemId, true});
    }
    PlaySynthSound(SND_BUILD, true);
}
void StartReload() {
    if (g_IsReloading || g_PlayerDying || g_WeaponMode > 7) return;
    int w = g_WeaponMode;
    int bonus = g_OwnedAttachments[3] ? 10 : 0;
    int maxCap = g_MaxClipAmmo[w] + ((w <= 4) ? bonus : 0);
    if (g_ClipAmmo[w] >= maxCap) return;
    if (0 >= g_ReserveAmmo[w] && g_GameMode == 1) { PlaySynthSound(SND_EMPTY); return; }

    g_IsReloading = true;
    g_ReloadDuration = (w == 5) ? 1.9f : ((w == 1) ? 1.1f : 1.4f);
    g_ReloadTimer = g_ReloadDuration;
    PlaySynthSound(SND_RELOAD);
}

void FinishReload() {
    int w = g_WeaponMode;
    int bonus = g_OwnedAttachments[3] ? 10 : 0;
    int maxCap = g_MaxClipAmmo[w] + ((w <= 4) ? bonus : 0);
    int needed = maxCap - g_ClipAmmo[w];
    if (g_GameMode == 2) g_ClipAmmo[w] = maxCap;
    else { int take = std::min(needed, g_ReserveAmmo[w]); g_ClipAmmo[w] += take; g_ReserveAmmo[w] -= take; }
    g_IsReloading = false;
    g_ReloadTimer = 0.0f;
}

void SlashWithKnife() {
    if (g_KnifeSlashAnim > 0.0f) return;
    g_KnifeSlashAnim = 0.35f;
    PlaySynthSound(SND_KNIFE);
    Vec3 eye = {g_PlayerPos.x, g_PlayerPos.y + 1.62f, g_PlayerPos.z};
    Vec3 dir = GetForwardVector();
    float dmg = 95.0f + g_SelectedKnife * 15.0f;

    for (auto& n : g_NPCs) {
        if (!n.alive || n.dying || n.isFriendly) continue;
        Vec3 diff = Vec3{n.pos.x, n.pos.y + 0.9f, n.pos.z} - eye;
        float dist = std::sqrt(diff.x * diff.x + diff.y * diff.y + diff.z * diff.z);
        if (3.8f >= dist) {
            n.hp -= dmg; PlaySynthSound(SND_HIT);
            if (0.0f >= n.hp) { n.dying = true; n.deathTimer = 4.5f; g_Kills++; }
        }
    }
    RayHit hit = CastVoxelRay(eye, dir, 3.6f);
    if (hit.hit && g_World[hit.x][hit.y][hit.z] == GLASS) {
        g_World[hit.x][hit.y][hit.z] = AIR; g_MeshDirty = true; PlaySynthSound(SND_HIT);
    }
}
void ThrowSelectedGrenade() {
    int gt = g_SelectedGrenade;
    if (0 >= g_GrenadeCounts[gt] && g_GameMode == 1) { PlaySynthSound(SND_EMPTY); return; }
    if (g_ThrowAnim > 0.0f) return;

    if (g_GameMode == 1) { g_GrenadeCounts[gt]--; SaveProgress(); }
    g_ThrowAnim = 0.42f;
    Vec3 eye = {g_PlayerPos.x, g_PlayerPos.y + 1.62f, g_PlayerPos.z};
    Vec3 dir = GetForwardVector();
    PlaySynthSound(SND_GRENADE);
    g_Grenades.push_back({eye + dir * 0.9f, {dir.x * 25.0f, dir.y * 25.0f + 5.2f, dir.z * 25.0f}, 2.4f, 0.0f, gt});
}

void FireWeapon() {
    if (g_IsReloading) return;
    int w = g_WeaponMode;
    if (w == 8) { SlashWithKnife(); return; }
    if (w == 9) { ThrowSelectedGrenade(); return; }

    if (!g_OwnedWeapons[w] && g_GameMode == 1) { PlaySynthSound(SND_EMPTY); return; }
    if (0 >= g_ClipAmmo[w]) { PlaySynthSound(SND_EMPTY); StartReload(); return; }

    g_ClipAmmo[w]--;
    Vec3 eye = {g_PlayerPos.x, g_PlayerPos.y + 1.62f, g_PlayerPos.z};
    Vec3 dir = GetForwardVector();
    g_MuzzleFlash = (g_EquippedAttachment == 2 || w == 4) ? 0.02f : 0.07f;
    if (w >= 1 && 5 >= w) {
        SoundType sType = (w == 1) ? SND_PISTOL : ((w == 2) ? SND_AK47 : ((w == 5) ? SND_AWP : SND_M4));
        PlaySynthSound(sType);
        g_Recoil = (w == 5) ? 0.22f : ((w == 2) ? 0.12f : 0.08f);
        g_WeaponPitchKick = (w == 5) ? 14.0f : ((w == 2) ? 5.0f : 3.5f);

        float baseDmg = (w == 5) ? 260.0f : ((w == 2) ? 74.0f : ((w == 3 || w == 4) ? 68.0f : 46.0f));
        float dmg = baseDmg + (g_RifleLevel - 1) * 18.0f;
        float range = (w == 5) ? 180.0f : 110.0f;
        Color3 tracerCol = (w == 5) ? Color3{1.0f, 0.25f, 0.25f} : ((w == 3 || w == 4) ? Color3{0.25f, 0.85f, 1.0f} : Color3{1.0f, 0.78f, 0.15f});
        g_Lasers.push_back({{eye.x + 0.25f, eye.y - 0.15f, eye.z}, eye + dir * range, tracerCol, 0.09f});

        for (auto& d : g_Drones) {
            if (!d.alive || d.dying || d.isFriendly) continue;
            Vec3 toD = d.pos - eye;
            float proj = toD.x * dir.x + toD.y * dir.y + toD.z * dir.z;
            if (proj > 0.0f && range > proj) {
                Vec3 err = d.pos - (eye + dir * proj);
                if (1.45f > (err.x * err.x + err.y * err.y + err.z * err.z)) {
                    d.hp -= dmg; PlaySynthSound(SND_HIT);
                    if (0.0f >= d.hp) { d.dying = true; d.deathTimer = 2.6f; d.vel = {0, 2.5f, 0}; g_Kills++; }
                    if (0 >= g_ClipAmmo[w]) StartReload();
                    return;
                }
            }
        }
        for (auto& n : g_NPCs) {
            if (!n.alive || n.dying || n.isFriendly) continue;
            Vec3 nCenter = {n.pos.x, n.pos.y + 0.9f, n.pos.z};
            Vec3 toN = nCenter - eye;
            float proj = toN.x * dir.x + toN.y * dir.y + toN.z * dir.z;
            if (proj > 0.0f && range > proj) {
                Vec3 err = nCenter - (eye + dir * proj);
                if (1.35f > (err.x * err.x + err.y * err.y + err.z * err.z)) {
                    n.hp -= dmg; PlaySynthSound(SND_HIT);
                    if (0.0f >= n.hp) { n.dying = true; n.deathTimer = 4.5f; g_Kills++; }
                    if (0 >= g_ClipAmmo[w]) StartReload();
                    return;
                }
            }
        }
        RayHit hit = CastVoxelRay(eye, dir, range);
        if (hit.hit) {
            ExplodeAt({hit.x + 0.5f, hit.y + 0.5f, hit.z + 0.5f}, (w == 5) ? 2.4f : 1.5f, false);
        }
        if (0 >= g_ClipAmmo[w]) StartReload();
    }
    else if (w == 6) {
        PlaySynthSound(SND_GRENADE);
        g_Recoil = 0.16f; g_WeaponPitchKick = 11.0f;
        g_Grenades.push_back({eye + dir * 0.9f, {dir.x * 28.0f, dir.y * 28.0f + 4.8f, dir.z * 28.0f}, 2.4f, 0.0f, 0});
        if (0 >= g_ClipAmmo[6]) StartReload();
    } else if (w == 7) {
        PlaySynthSound(SND_RAILGUN);
        g_Recoil = 0.20f; g_WeaponPitchKick = 9.0f;
        g_Lasers.push_back({{eye.x + 0.25f, eye.y - 0.18f, eye.z}, eye + dir * 75.0f, {0.1f, 1.0f, 0.9f}, 0.22f});
        for (float step = 1.0f; 75.0f >= step; step += 0.65f) {
            Vec3 p = eye + dir * step;
            for (auto& d : g_Drones) {
                if (!d.alive || d.dying || d.isFriendly) continue;
                Vec3 diff = d.pos - p;
                if (1.6f > (diff.x * diff.x + diff.y * diff.y + diff.z * diff.z)) { d.hp = 0; d.dying = true; d.deathTimer = 2.6f; g_Kills++; }
            }
            for (auto& n : g_NPCs) {
                if (!n.alive || n.dying || n.isFriendly) continue;
                Vec3 diff = Vec3{n.pos.x, n.pos.y + 0.9f, n.pos.z} - p;
                if (1.5f > (diff.x * diff.x + diff.y * diff.y + diff.z * diff.z)) { n.hp = 0; n.dying = true; n.deathTimer = 4.5f; g_Kills++; }
            }
            int bx = (int)std::floor(p.x), by = (int)std::floor(p.y), bz = (int)std::floor(p.z);
            if (InBounds(bx, by, bz) && by >= 1 && g_World[bx][by][bz] != AIR && g_World[bx][by][bz] != TRUE_GOLD) {
                uint8_t t = g_World[bx][by][bz];
                g_World[bx][by][bz] = AIR; g_MeshDirty = true;
                if (t == TNT) ExplodeInternal({bx + 0.5f, by + 0.5f, bz + 0.5f}, 5.2f);
            }
        }
        CheckStructuralIntegrity();
        if (0 >= g_ClipAmmo[7]) StartReload();
    }
}
void InitNetwork(int mode) {
    if (g_Sock != INVALID_SOCKET) { closesocket(g_Sock); g_Sock = INVALID_SOCKET; }
    WSADATA wsa; WSAStartup(MAKEWORD(2, 2), &wsa);
    g_Sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    u_long nonBlocking = 1; ioctlsocket(g_Sock, FIONBIO, &nonBlocking);
    if (mode == NET_HOST) {
        sockaddr_in local = {}; local.sin_family = AF_INET; local.sin_port = htons(27015); local.sin_addr.s_addr = INADDR_ANY;
        if (bind(g_Sock, (sockaddr*)&local, sizeof(local)) == 0) { g_NetMode = NET_HOST; g_PeerConnected = false; PlaySynthSound(SND_BUILD, true); }
    } else if (mode == NET_CLIENT) {
        std::string ip = "127.0.0.1"; std::ifstream f("server_ip.txt");
        if (f.is_open()) { std::string line; if (std::getline(f, line) && !line.empty()) ip = line; }
        g_PeerAddr = {}; g_PeerAddr.sin_family = AF_INET; g_PeerAddr.sin_port = htons(27015);
        inet_pton(AF_INET, ip.c_str(), &g_PeerAddr.sin_addr);
        g_NetMode = NET_CLIENT; g_PeerConnected = true; PlaySynthSound(SND_RAILGUN, true);
    }
}

void PollNetwork(float dt) {
    if (g_NetMode == NET_OFFLINE || g_Sock == INVALID_SOCKET) return;
    NetPacket pkt; sockaddr_in sender = {}; int senderLen = sizeof(sender);
    while (true) {
        int bytes = recvfrom(g_Sock, (char*)&pkt, sizeof(pkt), 0, (sockaddr*)&sender, &senderLen);
        if (0 >= bytes) break;
        if (g_NetMode == NET_HOST) { g_PeerAddr = sender; g_PeerConnected = true; }
        g_PeerTimeout = 5.0f;
        if (pkt.type == 1) { g_RemotePos = {pkt.x, pkt.y, pkt.z}; g_RemoteYaw = pkt.yaw; g_RemotePitch = pkt.pitch; }
        else if (pkt.type == 2) ExplodeAt({pkt.x, pkt.y, pkt.z}, pkt.param, true);
        else if (pkt.type == 3) { int bx = (int)pkt.x, by = (int)pkt.y, bz = (int)pkt.z; if (InBounds(bx, by, bz)) { g_World[bx][by][bz] = pkt.blockOrWeapon; g_MeshDirty = true; } }
    }
    if (g_PeerTimeout > 0.0f) { g_PeerTimeout -= dt; if (0.0f >= g_PeerTimeout && g_NetMode == NET_HOST) g_PeerConnected = false; }
    if (g_AppState == STATE_PLAYING) SendNetPacket({1, g_PlayerPos.x, g_PlayerPos.y, g_PlayerPos.z, g_Yaw, g_Pitch, 0.0f, (uint8_t)g_WeaponMode});
}

bool CheckEntityCollision(Vec3 p, float r, float h) {
    // Невидимый барьер по периметру всей карты, чтобы нельзя было провалиться за край!
    if (2.0f > p.x || p.x > (WORLD_X - 2.0f) || 2.0f > p.z || p.z > (WORLD_Z - 2.0f) || 1.0f > p.y) return true;
    for (float dx : {-r, r}) {
        for (float dz : {-r, r}) {
            for (float dy : {0.1f, h * 0.5f, h}) {
                if (GetVoxel((int)std::floor(p.x + dx), (int)std::floor(p.y + dy), (int)std::floor(p.z + dz)) != AIR) return true;
            }
        }
    }
    return false;
}
void DamagePlayer(float dmg) {
    if (g_PlayerDying || g_LevelCleared) return;
    if (g_PlayerArmor > 0.0f) {
        float absorbed = std::min(g_PlayerArmor, dmg);
        g_PlayerArmor -= absorbed; dmg -= absorbed;
    }
    g_PlayerHP = std::max(0.0f, g_PlayerHP - dmg);
    g_DamageFlash = 0.45f;
    PlaySynthSound(SND_HIT);
}

bool IsPlayerInSmoke() {
    for (const auto& z : g_Zones) {
        if (z.zType != 2) continue;
        Vec3 diff = g_PlayerPos - z.pos;
        if (z.radius * z.radius >= diff.x * diff.x + diff.y * diff.y + diff.z * diff.z) return true;
    }
    return false;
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
    if (g_InspectAnim > 0.0f) g_InspectAnim = std::max(0.0f, g_InspectAnim - dt);
    if (g_ThrowAnim > 0.0f) g_ThrowAnim = std::max(0.0f, g_ThrowAnim - dt);
    if (g_KnifeSlashAnim > 0.0f) g_KnifeSlashAnim = std::max(0.0f, g_KnifeSlashAnim - dt);
    if (g_DrawAnim > 0.0f) g_DrawAnim = std::max(0.0f, g_DrawAnim - dt);

    if (g_FlashBlindTimer > 0.0f) g_FlashBlindTimer = std::max(0.0f, g_FlashBlindTimer - dt);
    if (g_GModScreenShake > 0.0f) g_GModScreenShake = std::max(0.0f, g_GModScreenShake - dt);

    if (g_IsReloading) { g_ReloadTimer -= dt; if (0.0f >= g_ReloadTimer) FinishReload(); }
    for (size_t i = 0; g_Zones.size() > i;) {
        g_Zones[i].life -= dt;
        g_Zones[i].tickTimer += dt;
        if (0.0f >= g_Zones[i].life) { g_Zones[i] = g_Zones.back(); g_Zones.pop_back(); continue; }
        if (g_Zones[i].zType == 1 && g_Zones[i].tickTimer >= 1.0f) {
            g_Zones[i].tickTimer = 0.0f;
            float rSq = g_Zones[i].radius * g_Zones[i].radius;
            Vec3 pDiff = g_PlayerPos - g_Zones[i].pos;
            if (rSq >= pDiff.x * pDiff.x + pDiff.y * pDiff.y + pDiff.z * pDiff.z) DamagePlayer(3.0f);
            for (auto& n : g_NPCs) {
                if (!n.alive || n.dying) continue;
                Vec3 nDiff = n.pos - g_Zones[i].pos;
                if (rSq >= nDiff.x * nDiff.x + nDiff.y * nDiff.y + nDiff.z * nDiff.z) {
                    n.hp -= 3.0f;
                    if (0.0f >= n.hp) { n.dying = true; n.deathTimer = 4.5f; if (!n.isFriendly) g_Kills++; }
                }
            }
        }
        ++i;
    }

    if (g_AppState != STATE_PLAYING) {
        g_MenuCamAngle += dt * 0.18f;
        int activeDrones = 0, activeNPCs = 0;
        for (const auto& d : g_Drones) if (d.alive && !d.dying) activeDrones++;
        for (const auto& n : g_NPCs) if (n.alive && !n.dying) activeNPCs++;
        if (2 > activeDrones || 6 > activeNPCs) SpawnLevelWave(2, 8, 1);
    }

    if (g_AppState == STATE_PLAYING) {
        if (!g_PlayerDying && !g_IsReloading && g_MouseLeftDown && (g_WeaponMode >= 2 && 4 >= g_WeaponMode) && 0.0f >= g_AutoFireCooldown) {
            FireWeapon();
            g_AutoFireCooldown = (g_WeaponMode == 2) ? 0.10f : 0.09f;
        }

        if (g_GameMode == 1 && !g_TrueGoldFound) {
            Vec3 gDiff = g_PlayerPos - g_TrueGoldPos;
            if (4.5f * 4.5f >= gDiff.x * gDiff.x + gDiff.y * gDiff.y + gDiff.z * gDiff.z) {
                g_TrueGoldFound = true;
                g_Coins += 150;
                int gx = (int)std::floor(g_TrueGoldPos.x);
                int gy = (int)std::floor(g_TrueGoldPos.y);
                int gz = (int)std::floor(g_TrueGoldPos.z);
                if (InBounds(gx, gy, gz) && g_World[gx][gy][gz] == TRUE_GOLD) {
                    g_World[gx][gy][gz] = AIR;
                    g_MeshDirty = true;
                }
                SaveProgress();
                PlaySynthSound(SND_RAILGUN);
            }
        }

        if (g_GameMode == 1 && !g_LevelCleared && !g_PlayerDying) {
            int remDrones = 0, remEnemies = 0;
            for (const auto& d : g_Drones) if (d.alive && !d.dying && !d.isFriendly) remDrones++;
            for (const auto& n : g_NPCs) if (n.alive && !n.dying && !n.isFriendly) remEnemies++;

            if (remDrones == 0 && remEnemies == 0 && g_TrueGoldFound) {
                g_LevelCleared = true;
                g_LevelClearTimer = 3.5f;
                g_LastRewardCoins = 80 + g_CurrentLevel * 15;
                g_Coins += g_LastRewardCoins;
                if (MAX_LEVELS > g_CurrentLevel) { g_CurrentLevel++; g_MaxUnlockedLevel = std::max(g_MaxUnlockedLevel, g_CurrentLevel); }
                SaveProgress();
                PlaySynthSound(SND_RAILGUN);
            }
        }
        if (g_LevelCleared) { g_LevelClearTimer -= dt; if (0.0f >= g_LevelClearTimer) GenerateMegacityLevel(g_CurrentLevel); }

        if (!g_PlayerDying && g_MountedVehicleIdx >= 0 && (int)g_Vehicles.size() > g_MountedVehicleIdx) {
            Vehicle& v = g_Vehicles[g_MountedVehicleIdx];
            v.yaw = g_Yaw;
            float radYaw = v.yaw * PI / 180.0f;
            Vec3 fwd = {std::sin(radYaw), 0.0f, std::cos(radYaw)};
            Vec3 right = {std::cos(radYaw), 0.0f, -std::sin(radYaw)};

            if (v.vType == 1 || v.vType == 2) {
                // Потужнолёт (1) и Корова из Rust (2) — свободный полёт в воздухе!
                float flySpd = g_Keys[VK_SHIFT] ? 32.0f : 18.0f;
                Vec3 move = {0, 0, 0};
                if (g_Keys['W']) move = move + fwd * flySpd;
                if (g_Keys['S']) move = move - fwd * flySpd;
                if (g_Keys['D']) move = move - right * flySpd;
                if (g_Keys['A']) move = move + right * flySpd;
                if (g_Keys[VK_SPACE]) move.y += 14.0f;
                if (g_Keys[VK_CONTROL]) move.y -= 14.0f;
                Vec3 np = v.pos + move * dt;
                np.x = std::clamp(np.x, 3.0f, (float)(WORLD_X - 3));
                np.z = std::clamp(np.z, 3.0f, (float)(WORLD_Z - 3));
                np.y = std::clamp(np.y, 1.5f, (float)(WORLD_Y - 3));
                v.pos = np;
                v.speedKmh = std::sqrt(move.x * move.x + move.y * move.y + move.z * move.z) * 3.6f;
            } else if (v.vType == 3) {
                // Чёрно-розовый электросамокат: разгон до 100 км/ч (27.78 м/с) + станты в воздухе!
                float maxMs = 27.78f; // 100 км/ч
                float curSpd = v.speedKmh / 3.6f;
                if (g_Keys['W']) curSpd = std::min(maxMs, curSpd + 14.5f * dt);
                else if (g_Keys['S']) curSpd = std::max(-8.0f, curSpd - 22.0f * dt);
                else curSpd *= std::pow(0.25f, dt);

                v.speedKmh = std::abs(curSpd) * 3.6f;
                v.vel.x = fwd.x * curSpd;
                v.vel.z = fwd.z * curSpd;
                v.vel.y -= 22.0f * dt;

                Vec3 nextV = v.pos + v.vel * dt;
                if (!CheckEntityCollision({nextV.x, v.pos.y, v.pos.z}, 0.4f, 1.4f)) v.pos.x = nextV.x;
                if (!CheckEntityCollision({v.pos.x, v.pos.y, nextV.z}, 0.4f, 1.4f)) v.pos.z = nextV.z;
                if (!CheckEntityCollision({v.pos.x, nextV.y, v.pos.z}, 0.4f, 1.4f)) {
                    v.pos.y = nextV.y;
                    if (g_Keys[VK_SHIFT]) v.stuntPitch += 420.0f * dt;
                    if (g_Keys['R']) v.stuntRoll += 540.0f * dt;
                } else {
                    if (0.0f > v.vel.y && g_Keys[VK_SPACE]) { v.vel.y = 11.5f; }
                    else { v.vel.y = 0.0f; v.stuntPitch = 0.0f; v.stuntRoll = 0.0f; }
                }
            }
            g_PlayerPos = v.pos;
        }
        else if (!g_PlayerDying) {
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
                move.x = (move.x / len) * speed; move.z = (move.z / len) * speed;
                g_WalkBob += dt * (g_Keys[VK_SHIFT] ? 14.0f : 9.5f);
            }

            if (g_Keys[VK_SPACE] && g_OnGround) { g_PlayerVel.y = 8.6f; g_OnGround = false; }
            g_PlayerVel.y -= 22.0f * dt;

            Vec3 nextX = {g_PlayerPos.x + move.x * dt, g_PlayerPos.y, g_PlayerPos.z};
            if (!CheckEntityCollision(nextX, 0.32f, 1.75f)) g_PlayerPos.x = nextX.x;

            Vec3 nextZ = {g_PlayerPos.x, g_PlayerPos.y, g_PlayerPos.z + move.z * dt};
            if (!CheckEntityCollision(nextZ, 0.32f, 1.75f)) g_PlayerPos.z = nextZ.z;

            Vec3 nextY = {g_PlayerPos.x, g_PlayerPos.y + g_PlayerVel.y * dt, g_PlayerPos.z};
            if (!CheckEntityCollision(nextY, 0.32f, 1.75f)) { g_PlayerPos.y = nextY.y; g_OnGround = false; }
            else { if (0.0f > g_PlayerVel.y) g_OnGround = true; g_PlayerVel.y = 0.0f; }
        }

        if (!g_PlayerDying && 0.0f >= g_PlayerHP) {
            g_PlayerDying = true; g_PlayerDeathTimer = 3.2f; g_PlayerDeathRoll = 0.0f; g_DamageFlash = 1.0f;
            PlaySynthSound(SND_EXPLOSION);
        }
        if (g_PlayerDying) {
            g_PlayerDeathTimer -= dt;
            g_PlayerDeathRoll = std::min(82.0f, g_PlayerDeathRoll + 115.0f * dt);
            g_Pitch = std::max(-45.0f, g_Pitch - 25.0f * dt);
            g_DamageFlash = 0.65f;
            if (0.0f >= g_PlayerDeathTimer) { g_PlayerDying = false; g_PlayerDeathRoll = 0.0f; g_Pitch = -8.0f; LoadCurrentModeWorld(); }
        }
    }
    Vec3 playerEye = {g_PlayerPos.x, g_PlayerPos.y + 1.4f, g_PlayerPos.z};
    bool playerHidden = IsPlayerInSmoke();

    for (auto& d : g_Drones) {
        if (!d.alive) continue;
        d.spinAngle += dt * (d.dying ? 950.0f : 420.0f);

        if (d.dying) {
            d.deathTimer -= dt; d.vel.y -= 16.0f * dt; d.pos = d.pos + d.vel * dt; d.tiltAngle += 240.0f * dt;
            if (1.5f >= d.pos.y || 0.0f >= d.deathTimer) { d.alive = false; ExplodeAt(d.pos, 3.2f, true); }
            continue;
        }

        d.hoverPhase += dt * 3.2f;
        Vec3 targetPos = (!d.isFriendly && g_AppState == STATE_PLAYING && !g_PlayerDying && !playerHidden)
                         ? playerEye : Vec3{96.0f + std::cos(d.hoverPhase * 0.4f) * 42.0f, 16.0f, 96.0f + std::sin(d.hoverPhase * 0.4f) * 42.0f};
        Vec3 toTarget = targetPos - d.pos;
        float dist = std::sqrt(toTarget.x * toTarget.x + toTarget.y * toTarget.y + toTarget.z * toTarget.z);

        if (dist > 0.1f) {
            Vec3 dirToT = toTarget * (1.0f / dist);
            float moveSpeed = (dist > 18.0f) ? 6.2f : -2.2f;
            d.pos.x = std::clamp(d.pos.x + dirToT.x * moveSpeed * dt, 4.0f, (float)(WORLD_X - 4));
            d.pos.z = std::clamp(d.pos.z + dirToT.z * moveSpeed * dt, 4.0f, (float)(WORLD_Z - 4));
            d.pos.y += (std::max(8.0f, targetPos.y + 6.0f) - d.pos.y) * 2.0f * dt;
        }

        d.shootCooldown -= dt;
        if (!d.isFriendly && !playerHidden && 58.0f > dist && 0.0f >= d.shootCooldown && g_AppState == STATE_PLAYING && !g_PlayerDying) {
            d.shootCooldown = std::max(1.1f, 2.3f - g_CurrentLevel * 0.02f);
            Vec3 dirToT = toTarget * (1.0f / std::max(0.1f, dist));
            RayHit wallCheck = CastVoxelRay(d.pos, dirToT, dist);
            if (!wallCheck.hit) {
                g_Lasers.push_back({d.pos, playerEye, {1.0f, 0.15f, 0.15f}, 0.16f});
                DamagePlayer(8.0f + g_CurrentLevel * 0.15f);
            }
        }
    }
    for (auto& n : g_NPCs) {
        if (!n.alive) continue;
        if (n.recoilAnim > 0.0f) n.recoilAnim = std::max(0.0f, n.recoilAnim - dt * 2.5f);
        if (n.blindTimer > 0.0f) { n.blindTimer = std::max(0.0f, n.blindTimer - dt); continue; }

        if (n.dying) {
            n.deathTilt = std::min(90.0f, n.deathTilt + 220.0f * dt); n.deathTimer -= dt;
            if (0.0f >= n.deathTimer) { n.alive = false; PlaySynthSound(SND_HIT); }
            continue;
        }

        n.walkPhase += dt * 7.5f;
        Vec3 bestTarget = n.isFriendly ? g_TrueGoldPos : playerEye;
        float bestDist = 999.0f;
        bool hasTarget = false;

        if (n.isFriendly) {
            // Союзный наёмник ищет ближайшего врага или ведёт игрока к Настоящему Золоту
            for (const auto& e : g_NPCs) {
                if (!e.alive || e.dying || e.isFriendly) continue;
                Vec3 diff = e.pos - n.pos;
                float d = std::sqrt(diff.x * diff.x + diff.y * diff.y + diff.z * diff.z);
                if (bestDist > d) { bestDist = d; bestTarget = {e.pos.x, e.pos.y + 0.9f, e.pos.z}; hasTarget = true; }
            }
            if (!hasTarget && !g_TrueGoldFound) { bestTarget = g_TrueGoldPos; Vec3 diff = bestTarget - n.pos; bestDist = std::sqrt(diff.x * diff.x + diff.z * diff.z); }
        } else if (g_AppState == STATE_PLAYING && !g_PlayerDying && !playerHidden) {
            Vec3 diff = playerEye - n.pos;
            bestDist = std::sqrt(diff.x * diff.x + diff.y * diff.y + diff.z * diff.z);
            bestTarget = playerEye; hasTarget = true;
        }

        if (bestDist > 6.0f && 180.0f > bestDist) {
            Vec3 dir = bestTarget - n.pos;
            n.yaw = std::atan2(dir.x, dir.z) * 180.0f / PI;
        }
        float moveX = std::sin(n.yaw * PI / 180.0f) * 4.8f;
        float moveZ = std::cos(n.yaw * PI / 180.0f) * 4.8f;

        n.vel.y -= 22.0f * dt;
        Vec3 tryX = {n.pos.x + moveX * dt, n.pos.y, n.pos.z};
        if (!CheckEntityCollision(tryX, 0.3f, 1.7f)) n.pos.x = tryX.x; else n.yaw += 95.0f;
        Vec3 tryZ = {n.pos.x, n.pos.y, n.pos.z + moveZ * dt};
        if (!CheckEntityCollision(tryZ, 0.3f, 1.7f)) n.pos.z = tryZ.z; else n.yaw -= 95.0f;
        Vec3 tryY = {n.pos.x, n.pos.y + n.vel.y * dt, n.pos.z};
        if (!CheckEntityCollision(tryY, 0.3f, 1.7f)) n.pos.y = tryY.y; else n.vel.y = 0.0f;

        n.shootCooldown -= dt;
        if (hasTarget && 55.0f > bestDist && 0.0f >= n.shootCooldown) {
            n.shootCooldown = std::max(0.9f, 1.6f - g_CurrentLevel * 0.015f);
            n.recoilAnim = 0.22f;
            Vec3 muzzle = {n.pos.x, n.pos.y + 1.25f, n.pos.z};
            Vec3 toT = bestTarget - muzzle;
            float dLen = std::max(0.1f, std::sqrt(toT.x * toT.x + toT.y * toT.y + toT.z * toT.z));
            RayHit wHit = CastVoxelRay(muzzle, toT * (1.0f / dLen), dLen);
            if (!wHit.hit) {
                g_Lasers.push_back({muzzle, bestTarget, n.isFriendly ? Color3{0.15f, 0.85f, 1.0f} : Color3{1.0f, 0.35f, 0.1f}, 0.12f});
                if (!n.isFriendly) DamagePlayer(5.0f + g_CurrentLevel * 0.12f);
                else {
                    for (auto& e : g_NPCs) {
                        if (!e.alive || e.dying || e.isFriendly) continue;
                        Vec3 ed = Vec3{e.pos.x, e.pos.y + 0.9f, e.pos.z} - bestTarget;
                        if (1.5f > (ed.x * ed.x + ed.y * ed.y + ed.z * ed.z)) { e.hp -= 35.0f; if (0.0f >= e.hp) { e.dying = true; e.deathTimer = 4.5f; g_Kills++; } }
                    }
                }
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
            int gt = g_Grenades[i].gType;
            g_Grenades[i] = g_Grenades.back(); g_Grenades.pop_back();
            DetonateSpecialGrenade(blastP, gt);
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
        if (1.18f > g_Debris[i].pos.y) { g_Debris[i].pos.y = 1.18f; g_Debris[i].vel.y *= -0.45f; g_Debris[i].vel.x *= 0.72f; g_Debris[i].vel.z *= 0.72f; }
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

void DrawDetailedGrenade(int gType, float scale) {
    glPushMatrix();
    glScalef(scale, scale, scale);
    Color3 steel = {0.65f, 0.68f, 0.72f};
    if (gType == 1) {
        // Бутылка Молотова с горящим фитилём
        DrawBox({0.0f, -0.04f, 0.0f}, 0.22f, 0.34f, 0.22f, {0.42f, 0.24f, 0.08f});
        DrawBox({0.0f, -0.06f, 0.0f}, 0.23f, 0.20f, 0.23f, {0.95f, 0.45f, 0.05f});
        DrawBox({0.0f, 0.20f, 0.0f}, 0.09f, 0.16f, 0.09f, {0.35f, 0.20f, 0.06f});
        DrawBox({0.0f, 0.32f, 0.0f}, 0.07f, 0.12f, 0.07f, {0.92f, 0.90f, 0.85f});
        DrawBox({0.0f, 0.40f, 0.0f}, 0.10f, 0.10f, 0.10f, {1.0f, 0.75f, 0.10f});
    } else if (gType == 2) {
        // Светошумовая флешка (сине-серая с отверстиями)
        DrawBox({0.0f, 0.0f, 0.0f}, 0.22f, 0.38f, 0.22f, {0.35f, 0.42f, 0.52f});
        DrawBox({0.0f, 0.08f, 0.0f}, 0.24f, 0.05f, 0.24f, {0.15f, 0.55f, 0.95f});
        DrawBox({0.0f, -0.08f, 0.0f}, 0.24f, 0.05f, 0.24f, {0.15f, 0.55f, 0.95f});
        DrawBox({0.0f, 0.23f, 0.0f}, 0.10f, 0.10f, 0.10f, steel);
        DrawBox({0.13f, 0.10f, 0.0f}, 0.04f, 0.26f, 0.07f, steel);
    } else if (gType == 3) {
        // Дымовая шашка (Smoke)
        DrawBox({0.0f, 0.0f, 0.0f}, 0.24f, 0.42f, 0.24f, {0.48f, 0.52f, 0.48f});
        DrawBox({0.0f, 0.0f, 0.0f}, 0.25f, 0.10f, 0.25f, {0.85f, 0.18f, 0.18f});
        DrawBox({0.0f, 0.25f, 0.0f}, 0.11f, 0.10f, 0.11f, steel);
    } else {
        // Осколочная граната с ребристым корпусом, запалом, скобой и кольцом
        Color3 olive = {0.22f, 0.38f, 0.20f}, darkOlive = {0.15f, 0.26f, 0.14f};
        DrawBox({0.0f, 0.0f, 0.0f}, 0.34f, 0.24f, 0.34f, olive);
        DrawBox({0.0f, 0.14f, 0.0f}, 0.26f, 0.10f, 0.26f, darkOlive);
        DrawBox({0.0f, -0.14f, 0.0f}, 0.26f, 0.10f, 0.26f, darkOlive);
        DrawBox({0.0f, 0.05f, 0.0f}, 0.37f, 0.04f, 0.37f, darkOlive);
        DrawBox({0.0f, -0.05f, 0.0f}, 0.37f, 0.04f, 0.37f, darkOlive);
        DrawBox({0.0f, 0.24f, 0.0f}, 0.11f, 0.12f, 0.11f, steel);
        DrawBox({0.13f, 0.12f, 0.0f}, 0.04f, 0.30f, 0.08f, steel);
        DrawBox({-0.11f, 0.25f, 0.0f}, 0.12f, 0.12f, 0.03f, {0.92f, 0.75f, 0.18f});
    }
    glPopMatrix();
}
void DrawCSGOKnife(int knifeId, int kSkin, float inspectProg, float slashProg, float drawProg) {
    Color3 bladeCol = GetKnifeSkinColor(kSkin);
    Color3 darkHandle = {0.14f, 0.15f, 0.18f};
    Color3 silver = {0.72f, 0.75f, 0.80f};

    float animProg = std::max(inspectProg, drawProg);

    glPushMatrix();
    if (drawProg > 0.0f) {
        float lift = (1.0f - drawProg) * -0.18f;
        glTranslatef(0.0f, lift, 0.0f);
    }
    if (slashProg > 0.0f) {
        float s = std::sin((slashProg / 0.35f) * PI);
        glTranslatef(-s * 0.18f, -s * 0.05f, -s * 0.25f);
        glRotatef(s * 65.0f, 0.0f, 1.0f, 0.0f);
    }

    if (knifeId == 0) {
        // 1. НОЖ-БАБОЧКА (Butterfly Knife) — кручение двух рукояток вокруг клинка
        float spin1 = std::sin(animProg * PI * 2.0f) * 180.0f;
        float spin2 = -std::sin(animProg * PI * 2.0f) * 160.0f;
        DrawBox({0.0f, 0.04f, -0.22f}, 0.015f, 0.045f, 0.32f, bladeCol);
        glPushMatrix();
        glTranslatef(-0.02f, 0.04f, -0.05f);
        glRotatef(spin1, 0.0f, 1.0f, 0.0f);
        DrawBox({0.0f, 0.0f, 0.14f}, 0.025f, 0.035f, 0.28f, darkHandle);
        glPopMatrix();
        glPushMatrix();
        glTranslatef(0.02f, 0.04f, -0.05f);
        glRotatef(spin2, 0.0f, 1.0f, 0.0f);
        DrawBox({0.0f, 0.0f, 0.14f}, 0.025f, 0.035f, 0.28f, darkHandle);
        glPopMatrix();
    } else if (knifeId == 1) {
        // 2. M9 BAYONET (Штык-нож с зубьями и кольцом)
        glRotatef(std::sin(animProg * PI) * 140.0f, 0.0f, 0.0f, 1.0f);
        DrawBox({0.0f, 0.04f, -0.24f}, 0.02f, 0.065f, 0.36f, bladeCol);
        DrawBox({0.0f, 0.08f, -0.22f}, 0.022f, 0.02f, 0.26f, silver);
        DrawBox({0.0f, 0.06f, -0.05f}, 0.03f, 0.12f, 0.03f, darkHandle);
        DrawBox({0.0f, 0.03f, 0.10f}, 0.045f, 0.055f, 0.26f, darkHandle);
    } else if (knifeId == 2) {
        // 3. СКЛАДНОЙ НОЖ (Flip Knife)
        float flipAngle = (animProg > 0.0f) ? std::max(0.0f, (1.0f - animProg * 2.5f) * 170.0f) : 0.0f;
        DrawBox({0.0f, 0.03f, 0.10f}, 0.04f, 0.05f, 0.28f, darkHandle);
        glPushMatrix();
        glTranslatef(0.0f, 0.04f, -0.04f);
        glRotatef(flipAngle, 1.0f, 0.0f, 0.0f);
        DrawBox({0.0f, 0.0f, -0.18f}, 0.016f, 0.05f, 0.34f, bladeCol);
        glPopMatrix();
    } else {
        // 4. СТИЛЕТ (Stiletto Knife)
        glRotatef(std::sin(animProg * PI) * 360.0f, 0.0f, 1.0f, 0.0f);
        DrawBox({0.0f, 0.04f, -0.24f}, 0.012f, 0.028f, 0.36f, bladeCol);
        DrawBox({0.0f, 0.04f, -0.05f}, 0.08f, 0.025f, 0.025f, silver);
        DrawBox({0.0f, 0.03f, 0.10f}, 0.035f, 0.04f, 0.26f, {0.45f, 0.22f, 0.08f});
    }
    glPopMatrix();
}
void DrawDetailedWeaponModel(int weaponId, int skinId, float reloadPhase, int attachId) {
    Color3 bodyCol = GetWeaponSkinColor(skinId);
    Color3 woodCol = {0.56f, 0.26f, 0.07f};
    Color3 darkSteel = {0.14f, 0.16f, 0.19f};
    Color3 silver = {0.65f, 0.68f, 0.72f};
    float animCurve = std::sin(reloadPhase * PI);

    // Отрисовка выбранного обвеса (Body Kit) на оружии: 1=Коллиматор, 2=Глушитель, 4=ЛЦУ
    if (weaponId >= 1 && 5 >= weaponId) {
        if (attachId == 1) {
            DrawBox({0.0f, 0.13f, -0.02f}, 0.06f, 0.06f, 0.10f, darkSteel);
            DrawBox({0.0f, 0.14f, -0.02f}, 0.04f, 0.03f, 0.02f, {0.1f, 0.95f, 1.0f});
        }
        if (attachId == 2 || weaponId == 4) {
            DrawBox({0.0f, 0.04f, -0.78f}, 0.055f, 0.055f, 0.26f, darkSteel); // Глушитель
        }
        if (attachId == 4) {
            DrawBox({0.06f, 0.03f, -0.32f}, 0.03f, 0.03f, 0.12f, {0.95f, 0.15f, 0.15f}); // Лазерный блок
        }
    }

    if (weaponId == 1) {
        // Пистолет
        DrawBox({0.0f, 0.06f, -0.06f}, 0.08f, 0.09f, 0.42f, bodyCol);
        DrawBox({0.0f, 0.01f, -0.04f}, 0.07f, 0.04f, 0.38f, darkSteel);
        glPushMatrix(); glTranslatef(0.0f, -0.11f, 0.11f); glRotatef(-16.0f, 1, 0, 0);
        DrawBox({0.0f, 0.0f, 0.0f}, 0.07f, 0.24f, 0.11f, darkSteel);
        DrawBox({0.0f, -0.04f - animCurve * 0.24f, 0.0f}, 0.05f, 0.22f, 0.08f, silver);
        glPopMatrix();
    } else if (weaponId == 2) {
        // АК-47
        DrawBox({0.0f, 0.03f, 0.02f}, 0.09f, 0.12f, 0.46f, bodyCol);
        DrawBox({0.0f, 0.01f, 0.42f}, 0.08f, 0.15f, 0.34f, woodCol);
        DrawBox({0.0f, 0.02f, -0.34f}, 0.09f, 0.10f, 0.26f, woodCol);
        DrawBox({0.0f, 0.04f, -0.62f}, 0.035f, 0.035f, 0.32f, darkSteel);
        glPushMatrix(); glTranslatef(0.0f, -0.12f - animCurve * 0.28f, -0.06f); glRotatef(22.0f, 1, 0, 0);
        DrawBox({0.0f, 0.0f, 0.0f}, 0.07f, 0.32f, 0.11f, darkSteel);
        glPopMatrix();
    } else if (weaponId == 3 || weaponId == 4) {
        // M4A4 и M4A1-S
        DrawBox({0.0f, 0.03f, 0.02f}, 0.09f, 0.12f, 0.48f, bodyCol);
        DrawBox({0.0f, 0.02f, 0.42f}, 0.07f, 0.14f, 0.32f, darkSteel); // Телескопический приклад
        DrawBox({0.0f, 0.03f, -0.34f}, 0.08f, 0.09f, 0.28f, darkSteel); // Цевьё RIS
        DrawBox({0.0f, 0.04f, -0.60f}, 0.03f, 0.03f, 0.28f, darkSteel);
        DrawBox({0.0f, -0.14f - animCurve * 0.26f, -0.06f}, 0.065f, 0.28f, 0.10f, darkSteel);
    } else if (weaponId == 5) {
        // Снайперская винтовка AWP (зелёно-стальной корпус + массивный оптический прицел)
        Color3 awpCol = (skinId == 0) ? Color3{0.18f, 0.36f, 0.22f} : bodyCol;
        DrawBox({0.0f, 0.02f, 0.10f}, 0.10f, 0.14f, 0.72f, awpCol);
        DrawBox({0.0f, 0.05f, -0.58f}, 0.04f, 0.04f, 0.65f, darkSteel);
        DrawBox({0.0f, 0.05f, -0.92f}, 0.06f, 0.06f, 0.08f, darkSteel); // Дульный тормоз
        DrawBox({0.0f, 0.15f, -0.06f}, 0.07f, 0.07f, 0.34f, darkSteel); // Оптический прицел
        DrawBox({0.0f, -0.12f - animCurve * 0.22f, -0.04f}, 0.07f, 0.18f, 0.12f, darkSteel);
    } else if (weaponId == 6) {
        // M32 Launcher
        DrawBox({0.0f, 0.05f, -0.28f}, 0.12f, 0.12f, 0.46f, darkSteel);
        DrawBox({0.0f, 0.02f, 0.02f}, 0.24f, 0.24f, 0.24f, bodyCol);
        DrawBox({0.0f, 0.04f, 0.34f}, 0.09f, 0.12f, 0.32f, darkSteel);
    } else if (weaponId == 7) {
        // Railgun
        DrawBox({0.0f, 0.02f, 0.15f}, 0.14f, 0.18f, 0.55f, bodyCol);
        DrawBox({0.0f, 0.08f, -0.35f}, 0.12f, 0.05f, 0.65f, darkSteel);
        DrawBox({0.0f, -0.03f, -0.35f}, 0.12f, 0.05f, 0.65f, darkSteel);
        DrawBox({0.0f, 0.025f, -0.32f}, 0.05f, 0.04f, 0.60f, {0.1f, 0.95f, 1.0f});
    }
}
void DrawPlayerThirdPersonModel(bool onScooter) {
    Color3 silverHelmet = {0.82f, 0.86f, 0.92f};
    Color3 jacket = {0.14f, 0.14f, 0.18f};
    Color3 flarePants = {0.12f, 0.14f, 0.22f}; // Штаны-клёш (расширяются книзу)
    Color3 balenciaga = {0.95f, 0.25f, 0.68f}; // Массивные кроссовки Balenciaga Track (чёрно-розовые)

    // Голова и серебряная каска
    DrawBox({0.0f, 1.66f, 0.0f}, 0.38f, 0.38f, 0.38f, {0.92f, 0.78f, 0.66f});
    DrawBox({0.0f, 1.82f, 0.0f}, 0.44f, 0.22f, 0.44f, silverHelmet);
    DrawBox({0.0f, 1.72f, 0.20f}, 0.34f, 0.10f, 0.08f, {0.10f, 0.85f, 1.0f}); // Визор каски

    // Куртка и руки (держат руль самоката)
    DrawBox({0.0f, 1.12f, 0.0f}, 0.56f, 0.68f, 0.32f, jacket);
    DrawBox({-0.34f, 1.10f, onScooter ? 0.22f : 0.0f}, 0.16f, 0.55f, 0.18f, jacket);
    DrawBox({0.34f, 1.10f, onScooter ? 0.22f : 0.0f}, 0.16f, 0.55f, 0.18f, jacket);

    // Штаны-клёш (верх узкий, низ широкий расклешённый)
    DrawBox({-0.15f, 0.58f, 0.0f}, 0.20f, 0.42f, 0.22f, flarePants);
    DrawBox({0.15f, 0.58f, 0.0f}, 0.20f, 0.42f, 0.22f, flarePants);
    DrawBox({-0.16f, 0.26f, 0.0f}, 0.32f, 0.34f, 0.34f, flarePants); // Широкий клёш снизу
    DrawBox({0.16f, 0.26f, 0.0f}, 0.32f, 0.34f, 0.34f, flarePants);

    // Массивные многослойные кроссовки Balenciaga Track
    DrawBox({-0.16f, 0.07f, 0.06f}, 0.26f, 0.14f, 0.42f, {0.10f, 0.10f, 0.12f});
    DrawBox({-0.16f, 0.04f, 0.06f}, 0.28f, 0.07f, 0.44f, balenciaga);
    DrawBox({0.16f, 0.07f, 0.06f}, 0.26f, 0.14f, 0.42f, {0.10f, 0.10f, 0.12f});
    DrawBox({0.16f, 0.04f, 0.06f}, 0.28f, 0.07f, 0.44f, balenciaga);
}

void DrawVehicleModel(const Vehicle& v, int idx) {
    glPushMatrix();
    glTranslatef(v.pos.x, v.pos.y, v.pos.z);
    glRotatef(v.yaw, 0.0f, 1.0f, 0.0f);
    glRotatef(v.stuntPitch, 1.0f, 0.0f, 0.0f);
    glRotatef(v.stuntRoll, 0.0f, 0.0f, 1.0f);

    if (v.vType == 1) {
        // ПОТУЖНОЛЁТ (Футуристичный реактивный флаер с крыльями и турбинами)
        DrawBox({0.0f, 0.35f, 0.0f}, 1.30f, 0.55f, 2.80f, {0.14f, 0.18f, 0.25f});
        DrawBox({0.0f, 0.65f, 0.30f}, 0.90f, 0.45f, 1.20f, {0.10f, 0.85f, 1.0f}); // Кабина
        DrawBox({0.0f, 0.35f, -0.20f}, 3.60f, 0.12f, 0.95f, {0.95f, 0.65f, 0.12f}); // Крылья
        DrawBox({-1.10f, 0.35f, -1.20f}, 0.45f, 0.45f, 0.80f, {0.95f, 0.25f, 0.15f}); // Турбина Л
        DrawBox({1.10f, 0.35f, -1.20f}, 0.45f, 0.45f, 0.80f, {0.95f, 0.25f, 0.15f}); // Турбина П
    } else if (v.vType == 2) {
        // КОРОВА ИЗ RUST (Пятнистое тело, рога, вымя, копыта и крылья для полёта!)
        DrawBox({0.0f, 0.95f, 0.0f}, 1.05f, 0.95f, 1.85f, {0.92f, 0.90f, 0.88f});
        DrawBox({0.35f, 1.05f, 0.20f}, 0.40f, 0.55f, 0.70f, {0.20f, 0.16f, 0.14f}); // Пятно
        DrawBox({-0.35f, 0.90f, -0.30f}, 0.40f, 0.50f, 0.65f, {0.20f, 0.16f, 0.14f});
        DrawBox({0.0f, 1.15f, 1.10f}, 0.68f, 0.65f, 0.62f, {0.88f, 0.85f, 0.82f}); // Голова
        DrawBox({0.0f, 0.98f, 1.42f}, 0.52f, 0.32f, 0.18f, {0.95f, 0.62f, 0.68f}); // Морда
        DrawBox({-0.38f, 1.52f, 1.05f}, 0.12f, 0.28f, 0.12f, {0.95f, 0.88f, 0.65f}); // Рог Л
        DrawBox({0.38f, 1.52f, 1.05f}, 0.12f, 0.28f, 0.12f, {0.95f, 0.88f, 0.65f}); // Рог П
        for (float lx : {-0.32f, 0.32f}) for (float lz : {-0.65f, 0.65f}) DrawBox({lx, 0.32f, lz}, 0.22f, 0.65f, 0.22f, {0.22f, 0.18f, 0.16f});
    } else if (v.vType == 3) {
        // ЧЁРНО-РОЗОВЫЙ ЭЛЕКТРОСАМОКАТ (Дека, колёса, рулевая стойка и розовый неон)
        DrawBox({0.0f, 0.16f, 0.0f}, 0.34f, 0.08f, 1.25f, {0.08f, 0.08f, 0.10f}); // Чёрная дека
        DrawBox({0.0f, 0.16f, 0.0f}, 0.38f, 0.04f, 1.15f, {0.98f, 0.20f, 0.68f}); // Розовая подсветка деки
        DrawBox({0.0f, 0.14f, 0.68f}, 0.12f, 0.28f, 0.28f, {0.98f, 0.20f, 0.68f}); // Переднее колесо
        DrawBox({0.0f, 0.14f, -0.68f}, 0.12f, 0.28f, 0.28f, {0.98f, 0.20f, 0.68f}); // Заднее колесо
        DrawBox({0.0f, 0.72f, 0.54f}, 0.08f, 1.10f, 0.08f, {0.10f, 0.10f, 0.12f}); // Рулевая стойка
        DrawBox({0.0f, 1.26f, 0.54f}, 0.66f, 0.07f, 0.08f, {0.98f, 0.20f, 0.68f}); // Розовый руль

        if (g_MountedVehicleIdx == idx) {
            glPushMatrix();
            glTranslatef(0.0f, 0.20f, -0.05f);
            DrawPlayerThirdPersonModel(true);
            glPopMatrix();
        }
    }
    glPopMatrix();
}
void DrawShopShowcase(float dt) {
    g_PreviewAngle += dt * 50.0f;
    glEnable(GL_DEPTH_TEST);
    glClear(GL_DEPTH_BUFFER_BIT);
    glViewport(g_Width / 2, 0, g_Width / 2, g_Height);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(45.0, (double)(g_Width / 2) / std::max(1, g_Height), 0.1, 50.0);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(0.0, 1.05, 3.10, 0.0, 0.85, 0.0, 0.0, 1.0, 0.0);

    glPushMatrix();
    glRotatef(g_PreviewAngle, 0.0f, 1.0f, 0.0f);
    DrawBox({0.0f, -0.05f, 0.0f}, 1.65f, 0.10f, 1.65f, {0.10f, 0.14f, 0.20f});
    DrawBox({0.0f, 0.01f, 0.0f}, 1.45f, 0.03f, 1.45f, {0.10f, 0.85f, 1.0f});

    // 3D-Агент-манекен на витрине магазина, на котором видно выбранную броню, оружие, нож и скин!
    Color3 vestCol = (g_ArmorTier == 3) ? Color3{0.95f, 0.65f, 0.12f} : ((g_ArmorTier == 2) ? Color3{0.18f, 0.60f, 0.95f} : ((g_ArmorTier == 1) ? Color3{0.25f, 0.45f, 0.28f} : Color3{0.16f, 0.18f, 0.22f}));
    DrawBox({-0.16f, 0.40f, 0.0f}, 0.22f, 0.80f, 0.24f, {0.14f, 0.16f, 0.20f});
    DrawBox({0.16f, 0.40f, 0.0f}, 0.22f, 0.80f, 0.24f, {0.14f, 0.16f, 0.20f});
    DrawBox({0.0f, 1.15f, 0.0f}, 0.64f, 0.78f, 0.36f, vestCol); // Тело + выбранная броня
    DrawBox({0.0f, 1.72f, 0.0f}, 0.42f, 0.42f, 0.42f, {0.18f, 0.20f, 0.24f}); // Шлем агента
    DrawBox({0.0f, 1.74f, 0.18f}, 0.34f, 0.14f, 0.10f, {0.10f, 0.95f, 1.0f}); // Визор
    DrawBox({-0.42f, 1.15f, 0.15f}, 0.18f, 0.62f, 0.20f, vestCol);
    DrawBox({0.42f, 1.15f, 0.25f}, 0.18f, 0.62f, 0.20f, vestCol);

    // Оружие / Нож / Граната в руках агента
    glPushMatrix();
    glTranslatef(0.42f, 1.15f, 0.55f);
    if (g_ShopTab == 2) DrawDetailedGrenade(g_SelectedGrenade, 1.1f);
    else if (g_ShopTab == 6 && g_SelectedShopItem >= 9) DrawCSGOKnife(g_SelectedKnife, g_KnifeSkins[g_SelectedKnife], 0.0f, 0.0f, 0.0f);
    else {
        int previewW = (g_WeaponMode >= 1 && 7 >= g_WeaponMode) ? g_WeaponMode : 2;
        DrawDetailedWeaponModel(previewW, g_SelectedSkin, 0.0f, g_EquippedAttachment);
    }
    glPopMatrix();

    glPopMatrix();
    glViewport(0, 0, g_Width, g_Height);
    glDisable(GL_DEPTH_TEST);
}
void DrawDroneModel(const EnemyDrone& d) {
    glPushMatrix();
    glTranslatef(d.pos.x, d.pos.y, d.pos.z);
    glRotatef(d.dying ? d.tiltAngle : 14.0f, 1.0f, 0.0f, d.dying ? 1.0f : 0.0f);
    Color3 bodyCol = d.dying ? Color3{1.0f, 0.25f, 0.0f} : (d.isFriendly ? Color3{0.12f, 0.55f, 0.95f} : Color3{0.16f, 0.18f, 0.22f});
    DrawBox({0, 0, 0}, 1.15f, 0.45f, 1.15f, bodyCol);
    DrawBox({0, 0, 0.54f}, 0.55f, 0.22f, 0.15f, d.isFriendly ? Color3{0.1f, 0.95f, 1.0f} : Color3{1.0f, 0.12f, 0.12f});
    for (float rx : {-0.75f, 0.75f}) for (float rz : {-0.75f, 0.75f}) {
        glPushMatrix(); glTranslatef(rx, 0.28f, rz); glRotatef(d.spinAngle, 0, 1, 0);
        DrawBox({0, 0, 0}, 0.85f, 0.05f, 0.16f, {0.35f, 0.85f, 1.0f}); glPopMatrix();
    }
    glPopMatrix();
}

void DrawNPCModel(const GroundNPC& n) {
    Color3 armor = n.isFriendly ? ((n.npcClass == 2) ? Color3{0.10f, 0.85f, 0.55f} : Color3{0.12f, 0.55f, 0.95f}) : Color3{0.92f, 0.18f, 0.18f};
    if (n.dying) armor = {0.35f, 0.10f, 0.10f};
    Color3 visor = (n.blindTimer > 0.0f) ? Color3{1.0f, 1.0f, 1.0f} : (n.isFriendly ? Color3{0.35f, 0.95f, 1.0f} : Color3{1.0f, 0.85f, 0.15f});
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

struct UIButton { int id, x, y, w, h; const char* label; Color3 accent; };
std::vector<UIButton> g_ActiveButtons;

void DrawMenuButton(int id, int x, int y, int w, int h, const char* label, Color3 accent, int mx, int my) {
    g_ActiveButtons.push_back({id, x, y, w, h, label, accent});
    bool hover = (mx >= x && (x + w) >= mx && my >= y && (y + h) >= my);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(hover ? accent.r * 0.45f : 0.08f, hover ? accent.g * 0.45f : 0.10f, hover ? accent.b * 0.45f : 0.15f, 0.90f);
    glBegin(GL_QUADS); glVertex2i(x, y); glVertex2i(x + w, y); glVertex2i(x + w, y + h); glVertex2i(x, y + h); glEnd();
    glDisable(GL_BLEND);
    glColor3f(accent.r, accent.g, accent.b);
    glBegin(GL_QUADS); glVertex2i(x, y); glVertex2i(x + 6, y); glVertex2i(x + 6, y + h); glVertex2i(x, y + h); glEnd();
    glLineWidth(hover ? 2.0f : 1.0f);
    glBegin(GL_LINE_LOOP); glVertex2i(x, y); glVertex2i(x + w, y); glVertex2i(x + w, y + h); glVertex2i(x, y + h); glEnd();
    DrawHUDText((float)(x + 16), (float)(y + h / 2 + 6), label, hover ? Color3{1.0f, 1.0f, 1.0f} : Color3{0.88f, 0.92f, 0.96f});
}
void RenderFrame() {
    if (g_MeshDirty) RebuildWorldMesh();
    glViewport(0, 0, g_Width, g_Height);
    float skyR = 0.02f + 0.16f * g_SkyLight, skyG = 0.03f + 0.34f * g_SkyLight, skyB = 0.07f + 0.58f * g_SkyLight;
    glClearColor(skyR, skyG, skyB, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    float fogCol[4] = {skyR, skyG, skyB, 1.0f};
    glFogfv(GL_FOG_COLOR, fogCol);
    float farDist = (g_GraphicsQuality == 0) ? 130.0f : ((g_GraphicsQuality == 1) ? 210.0f : 310.0f);
    glFogf(GL_FOG_START, farDist * 0.25f); glFogf(GL_FOG_END, farDist * 0.92f);

    float activeFOV = g_PlayerFOV;
    if (g_AppState == STATE_PLAYING && g_IsAiming && g_MountedVehicleIdx == -1) {
        activeFOV = (g_WeaponMode == 5) ? 22.0f : 48.0f; // Зум прицеливания (AWP 22 град, автоматы 48 град)
    }

    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    gluPerspective(activeFOV, (double)g_Width / std::max(1, g_Height), 0.1, farDist);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();

    Vec3 eye, dir;
    bool inWorldCam = (g_AppState == STATE_PLAYING || g_AppState == STATE_PAUSE || (g_AppState == STATE_SHOP && g_PrevState == STATE_PAUSE) || (g_AppState == STATE_SETTINGS && g_PrevState == STATE_PAUSE));
    if (!inWorldCam) {
        eye = {96.0f + std::cos(g_MenuCamAngle) * 58.0f, 30.0f, 96.0f + std::sin(g_MenuCamAngle) * 58.0f};
        gluLookAt(eye.x, eye.y, eye.z, 96.0f, 10.0f, 96.0f, 0.0, 1.0, 0.0);
    } else if (g_MountedVehicleIdx >= 0 || g_ThirdPerson) {
        dir = GetForwardVector();
        Vec3 target = {g_PlayerPos.x, g_PlayerPos.y + 1.35f, g_PlayerPos.z};
        eye = {target.x - dir.x * 4.5f, target.y - dir.y * 2.5f + 1.4f, target.z - dir.z * 4.5f};
        gluLookAt(eye.x, eye.y, eye.z, target.x, target.y, target.z, 0.0, 1.0, 0.0);
    }
    else {
        float shakeX = (g_GModScreenShake > 0.0f) ? (std::sin(g_GModScreenShake * 80.0f) * g_GModScreenShake * 0.25f) : 0.0f;
        float eyeHeight = g_PlayerDying ? std::max(0.35f, 1.62f * (1.0f - g_PlayerDeathRoll / 90.0f)) : 1.62f;
        eye = {g_PlayerPos.x + shakeX, g_PlayerPos.y + eyeHeight, g_PlayerPos.z};
        dir = GetForwardVector();
        glRotatef(g_PlayerDeathRoll, 0.0f, 0.0f, 1.0f);
        gluLookAt(eye.x, eye.y, eye.z, eye.x + dir.x, eye.y + dir.y, eye.z + dir.z, 0.0, 1.0, 0.0);
    }
    if (!g_WorldMesh.empty()) {
        glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, g_AtlasTex);
        glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY); glEnableClientState(GL_COLOR_ARRAY);
        glVertexPointer(3, GL_FLOAT, sizeof(Vertex), &g_WorldMesh[0].x);
        glTexCoordPointer(2, GL_FLOAT, sizeof(Vertex), &g_WorldMesh[0].u);
        glColorPointer(3, GL_FLOAT, sizeof(Vertex), &g_WorldMesh[0].r);
        glDrawArrays(GL_QUADS, 0, (GLsizei)g_WorldMesh.size());
        glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_VERTEX_ARRAY);
        glDisable(GL_TEXTURE_2D);
    }

    int aliveDrones = 0, aliveEnemies = 0;
    for (const auto& d : g_Drones) if (d.alive) { DrawDroneModel(d); if (!d.dying && !d.isFriendly) aliveDrones++; }
    for (const auto& n : g_NPCs) if (n.alive) { DrawNPCModel(n); if (!n.isFriendly && !n.dying) aliveEnemies++; }
    for (size_t i = 0; g_Vehicles.size() > i; ++i) if (g_Vehicles[i].active) DrawVehicleModel(g_Vehicles[i], (int)i);
        if (g_AppState == STATE_PLAYING && g_ThirdPerson && g_MountedVehicleIdx == -1) {
        glPushMatrix();
        glTranslatef(g_PlayerPos.x, g_PlayerPos.y, g_PlayerPos.z);
        glRotatef(g_Yaw, 0.0f, 1.0f, 0.0f);
        DrawPlayerThirdPersonModel(false);
        glPopMatrix();
    }

    for (const auto& d : g_Debris) DrawBox(d.pos, d.size, d.size, d.size, d.col);
    for (const auto& g : g_Grenades) {
        glPushMatrix(); glTranslatef(g.pos.x, g.pos.y, g.pos.z); glRotatef(g.spin, 1.0f, 1.0f, 0.0f);
        DrawDetailedGrenade(g.gType, 0.95f); glPopMatrix();
    }

    // Отрисовка огненных зон Молотова и густого дыма Смоука
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (const auto& z : g_Zones) {
        if (z.zType == 1) glColor4f(1.0f, 0.35f, 0.05f, 0.55f);
        else glColor4f(0.75f, 0.78f, 0.82f, 0.72f);
        float h = (z.zType == 1) ? 0.6f : 4.2f;
        DrawBox({z.pos.x, z.pos.y + h * 0.5f, z.pos.z}, z.radius * 1.6f, h, z.radius * 1.6f, (z.zType == 1) ? Color3{1.0f, 0.4f, 0.05f} : Color3{0.78f, 0.80f, 0.84f});
    }
    glDisable(GL_BLEND);
    glLineWidth(3.0f);
    glBegin(GL_LINES);
    for (const auto& l : g_Lasers) { glColor3f(l.col.r, l.col.g, l.col.b); glVertex3f(l.start.x, l.start.y, l.start.z); glVertex3f(l.end.x, l.end.y, l.end.z); }
    glEnd();

    if (g_AppState == STATE_PLAYING && !g_PlayerDying && g_MountedVehicleIdx == -1 && !g_ThirdPerson) {
        RayHit lookHit = CastVoxelRay(eye, dir, 45.0f);
        if (lookHit.hit) DrawWireCube(lookHit.x, lookHit.y, lookHit.z);

        // Если включён оптический прицел AWP (ПКМ), 3D-модель в руках скрываем для чистого прицела
        if (!(g_IsAiming && g_WeaponMode == 5)) {
            glClear(GL_DEPTH_BUFFER_BIT);
            glLoadIdentity();
            float bobX = std::cos(g_WalkBob) * 0.014f;
            float bobY = std::abs(std::sin(g_WalkBob)) * 0.014f;
            float aimX = g_IsAiming ? 0.0f : (0.34f + bobX);
            float aimY = g_IsAiming ? -0.22f : (-0.26f - bobY);

            float reloadPhase = g_IsReloading ? std::clamp(1.0f - (g_ReloadTimer / g_ReloadDuration), 0.0f, 1.0f) : 0.0f;
            float inspectProg = (g_InspectAnim > 0.0f) ? (1.0f - g_InspectAnim / 1.8f) : 0.0f;
            float drawProg = (g_DrawAnim > 0.0f) ? (1.0f - g_DrawAnim / 0.85f) : 0.0f;
            float throwBack = (g_ThrowAnim > 0.0f) ? std::sin((g_ThrowAnim / 0.42f) * PI) * 0.25f : 0.0f;


            glPushMatrix();
            glTranslatef(aimX, aimY - std::sin(reloadPhase * PI) * 0.06f, -0.66f + g_Recoil + throwBack);
            glRotatef(g_IsAiming ? 0.0f : 3.0f, 0.0f, 1.0f, 0.0f);
            glRotatef(g_WeaponPitchKick, 1.0f, 0.0f, 0.0f);
            glRotatef(std::sin(reloadPhase * PI) * 28.0f, 0.0f, 0.0f, 1.0f);
            float handSpin = std::sin(std::max(inspectProg, drawProg) * PI) * 45.0f;
            glRotatef(handSpin, 0.0f, 0.0f, 1.0f);
            glRotatef(handSpin * 0.6f, 1.0f, 0.0f, 0.0f);


            // Правая и левая 3D-руки бойца в тактических перчатках
            DrawBox({0.02f, -0.10f, 0.22f}, 0.11f, 0.11f, 0.34f, {0.14f, 0.16f, 0.20f}); // Правая рука
            if (g_WeaponMode <= 7) {
                DrawBox({-0.14f, -0.06f, -0.18f}, 0.10f, 0.10f, 0.28f, {0.14f, 0.16f, 0.20f}); // Левая рука на цевье
                DrawDetailedWeaponModel(g_WeaponMode, g_SelectedSkin, reloadPhase, g_EquippedAttachment);
                if (g_MuzzleFlash > 0.0f && !g_IsReloading) DrawBox({0.0f, 0.04f, -0.85f}, 0.18f, 0.18f, 0.14f, {1.0f, 0.85f, 0.25f});
            } else if (g_WeaponMode == 8) {
                DrawCSGOKnife(g_SelectedKnife, g_KnifeSkins[g_SelectedKnife], inspectProg, g_KnifeSlashAnim, drawProg);

            } else if (g_WeaponMode == 9) {
                glTranslatef(0.0f, 0.05f, -0.05f);
                DrawDetailedGrenade(g_SelectedGrenade, 0.72f); // Граната прямо в правой руке!
            }
            glPopMatrix();
        }
    }
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    glOrtho(0, g_Width, g_Height, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glDisable(GL_DEPTH_TEST); glDisable(GL_FOG);

    POINT mPos; GetCursorPos(&mPos); ScreenToClient(g_Hwnd, &mPos);
    g_ActiveButtons.clear();
    int slideOffset = (int)((1.0f - g_MenuSlide) * -420.0f);
    char buf[192];

    if (g_AppState == STATE_MENU) {
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(0.03f, 0.05f, 0.09f, 0.80f);
        glBegin(GL_QUADS); glVertex2i(0, 0); glVertex2i(460 + slideOffset, 0); glVertex2i(460 + slideOffset, g_Height); glVertex2i(0, g_Height); glEnd();
        glDisable(GL_BLEND);

        DrawHUDText((float)(48 + slideOffset), 85.0f, "B L A S T L I N E   v5.0", {0.15f, 0.92f, 1.0f});
        snprintf(buf, sizeof(buf), "CAMPAIGN: LEVEL %d / %d   |   COINS: %d", g_CurrentLevel, MAX_LEVELS, g_Coins);
        DrawHUDText((float)(48 + slideOffset), 118.0f, buf, {0.98f, 0.80f, 0.18f});

        snprintf(buf, sizeof(buf), "PLAY CAMPAIGN (LEVEL %d)", g_CurrentLevel);
        DrawMenuButton(1, 48 + slideOffset, 165, 360, 48, buf, {0.10f, 0.85f, 0.45f}, mPos.x, mPos.y);
        DrawMenuButton(2, 48 + slideOffset, 225, 360, 48, "PLAY SANDBOX (GMOD MENU [Q])", {0.15f, 0.75f, 1.0f}, mPos.x, mPos.y);
        DrawMenuButton(7, 48 + slideOffset, 285, 360, 48, "ARMORY & 3D AGENT SHOWCASE", {0.98f, 0.75f, 0.15f}, mPos.x, mPos.y);
        DrawMenuButton(3, 48 + slideOffset, 345, 360, 48, "MULTIPLAYER: HOST LAN", {0.95f, 0.55f, 0.10f}, mPos.x, mPos.y);
        DrawMenuButton(4, 48 + slideOffset, 405, 360, 48, "MULTIPLAYER: JOIN LAN", {0.85f, 0.45f, 0.95f}, mPos.x, mPos.y);
        DrawMenuButton(5, 48 + slideOffset, 465, 360, 48, "SETTINGS (AUDIO & GFX)", {0.65f, 0.75f, 0.85f}, mPos.x, mPos.y);
        DrawMenuButton(6, 48 + slideOffset, 525, 360, 48, "EXIT TO DESKTOP", {0.95f, 0.22f, 0.22f}, mPos.x, mPos.y);
    }
    else if (g_AppState == STATE_PAUSE) {
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(0.02f, 0.04f, 0.08f, 0.82f);
        glBegin(GL_QUADS); glVertex2i(0, 0); glVertex2i(g_Width, 0); glVertex2i(g_Width, g_Height); glVertex2i(0, g_Height); glEnd();
        glDisable(GL_BLEND);

        int px = g_Width / 2 - 190;
        DrawHUDText((float)px, 140.0f, "GAME PAUSED", {0.15f, 0.92f, 1.0f});
        DrawMenuButton(30, px, 220, 380, 52, "RESUME GAME", {0.10f, 0.85f, 0.45f}, mPos.x, mPos.y);
        DrawMenuButton(31, px, 288, 380, 52, "ARMORY & 3D AGENT", {0.98f, 0.75f, 0.15f}, mPos.x, mPos.y);
        DrawMenuButton(32, px, 356, 380, 52, "SETTINGS", {0.25f, 0.80f, 1.0f}, mPos.x, mPos.y);
        DrawMenuButton(33, px, 424, 380, 52, "QUIT TO MAIN MENU", {0.95f, 0.22f, 0.22f}, mPos.x, mPos.y);
    } else if (g_AppState == STATE_SHOP) {
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(0.03f, 0.05f, 0.09f, 0.94f);
        glBegin(GL_QUADS); glVertex2i(0, 0); glVertex2i(g_Width, 0); glVertex2i(g_Width, g_Height); glVertex2i(0, g_Height); glEnd();
        glDisable(GL_BLEND);

        snprintf(buf, sizeof(buf), "ARMORY (1 CLICK = PREVIEW | DOUBLE CLICK = BUY)   |   COINS: %d", g_Coins);
        DrawHUDText(36.0f, 46.0f, buf, {0.98f, 0.82f, 0.15f});

        const char* tabNames[7] = {"WEAPONS", "BODY KITS", "GRENADES", "ARMOR", "AMMO", "MERCENARIES", "SKINS"};
        for (int t = 0; 7 > t; ++t) {
            DrawMenuButton(100 + t, 36 + t * 132, 66, 126, 38, tabNames[t], (g_ShopTab == t) ? Color3{0.15f, 0.95f, 0.55f} : Color3{0.35f, 0.55f, 0.85f}, mPos.x, mPos.y);
        }
        int sx = 36;
        if (g_ShopTab == 0) {
            DrawMenuButton(201, sx, 124, 520, 42, g_OwnedWeapons[2] ? "KALASHNIKOV AK-47 [OWNED]" : "KALASHNIKOV AK-47 - 220 COINS", {0.95f, 0.65f, 0.15f}, mPos.x, mPos.y);
            DrawMenuButton(202, sx, 174, 520, 42, g_OwnedWeapons[3] ? "M4A4 CARBINE [OWNED]" : "M4A4 CARBINE - 240 COINS", {0.20f, 0.75f, 1.0f}, mPos.x, mPos.y);
            DrawMenuButton(203, sx, 224, 520, 42, g_OwnedWeapons[4] ? "M4A1-S SILENCED [OWNED]" : "M4A1-S SILENCED - 260 COINS", {0.20f, 0.85f, 0.85f}, mPos.x, mPos.y);
            DrawMenuButton(204, sx, 274, 520, 42, g_OwnedWeapons[5] ? "AWP SNIPER RIFLE [OWNED]" : "AWP SNIPER RIFLE - 400 COINS", {0.95f, 0.25f, 0.35f}, mPos.x, mPos.y);
            DrawMenuButton(205, sx, 324, 520, 42, g_OwnedWeapons[6] ? "M32 GRENADE LAUNCHER [OWNED]" : "M32 LAUNCHER - 180 COINS", {0.95f, 0.45f, 0.15f}, mPos.x, mPos.y);
            DrawMenuButton(206, sx, 374, 520, 42, g_OwnedWeapons[7] ? "RAILGUN PIERCER [OWNED]" : "RAILGUN PIERCER - 380 COINS", {0.15f, 0.85f, 1.0f}, mPos.x, mPos.y);
            snprintf(buf, sizeof(buf), "UPGRADE FIREPOWER (LVL %d -> %d) - 120 COINS", g_RifleLevel, g_RifleLevel + 1);
            DrawMenuButton(207, sx, 424, 520, 42, buf, {0.15f, 0.85f, 0.45f}, mPos.x, mPos.y);
        } else if (g_ShopTab == 1) {
            DrawMenuButton(211, sx, 124, 520, 44, g_OwnedAttachments[1] ? "HOLO SIGHT [OWNED / EQUIP]" : "HOLO SIGHT (BODY KIT) - 90 COINS", {0.20f, 0.85f, 1.0f}, mPos.x, mPos.y);
            DrawMenuButton(212, sx, 178, 520, 44, g_OwnedAttachments[2] ? "TACTICAL SILENCER [OWNED / EQUIP]" : "TACTICAL SILENCER - 110 COINS", {0.55f, 0.65f, 0.75f}, mPos.x, mPos.y);
            DrawMenuButton(213, sx, 232, 520, 44, g_OwnedAttachments[3] ? "EXTENDED MAG (+10 ROUNDS) [OWNED]" : "EXTENDED MAG (+10) - 130 COINS", {0.95f, 0.75f, 0.15f}, mPos.x, mPos.y);
            DrawMenuButton(214, sx, 286, 520, 44, g_OwnedAttachments[4] ? "LASER POINTER [OWNED / EQUIP]" : "LASER POINTER - 100 COINS", {0.95f, 0.22f, 0.22f}, mPos.x, mPos.y);
        } else if (g_ShopTab == 2) {
            snprintf(buf, sizeof(buf), "FRAG GRENADE (+2, NOW: %d) - 40 COINS", g_GrenadeCounts[0]);
            DrawMenuButton(221, sx, 124, 520, 44, buf, {0.25f, 0.85f, 0.35f}, mPos.x, mPos.y);
            snprintf(buf, sizeof(buf), "MOLOTOV COCKTAIL (+2, NOW: %d) - 55 COINS", g_GrenadeCounts[1]);
            DrawMenuButton(222, sx, 178, 520, 44, buf, {0.98f, 0.45f, 0.10f}, mPos.x, mPos.y);
            snprintf(buf, sizeof(buf), "FLASHBANG (+2, NOW: %d) - 45 COINS", g_GrenadeCounts[2]);
            DrawMenuButton(223, sx, 232, 520, 44, buf, {0.35f, 0.75f, 1.0f}, mPos.x, mPos.y);
            snprintf(buf, sizeof(buf), "SMOKE GRENADE (+2, NOW: %d) - 45 COINS", g_GrenadeCounts[3]);
            DrawMenuButton(224, sx, 286, 520, 44, buf, {0.75f, 0.78f, 0.82f}, mPos.x, mPos.y);
        } else if (g_ShopTab == 3) {
            DrawMenuButton(231, sx, 124, 520, 46, "KEVLAR VEST (+50 ARMOR) - 80 COINS", {0.30f, 0.75f, 0.45f}, mPos.x, mPos.y);
            DrawMenuButton(232, sx, 182, 520, 46, "TITANIUM RIG (+100 ARMOR) - 180 COINS", {0.20f, 0.65f, 1.0f}, mPos.x, mPos.y);
            DrawMenuButton(233, sx, 240, 520, 46, "JUGGERNAUT SUIT (+150 ARMOR) - 320 COINS", {0.98f, 0.75f, 0.15f}, mPos.x, mPos.y);
        } else if (g_ShopTab == 4) {
            DrawMenuButton(241, sx, 124, 520, 48, "REFILL ALL AMMO (PISTOL/AK/M4/AWP/M32) - 40 COINS", {0.15f, 0.90f, 0.55f}, mPos.x, mPos.y);
        }
        else if (g_ShopTab == 5) {
            snprintf(buf, sizeof(buf), "HIRE GOLD RECON AGENT (FINDS TRUE GOLD, NOW: %d) - 140 COINS", g_HiredRecons);
            DrawMenuButton(251, sx, 124, 540, 46, buf, {0.20f, 0.85f, 1.0f}, mPos.x, mPos.y);
            snprintf(buf, sizeof(buf), "HIRE HEAVY ASSAULT MERC (NOW: %d) - 180 COINS", g_HiredHeavies);
            DrawMenuButton(252, sx, 182, 540, 46, buf, {0.15f, 0.90f, 0.55f}, mPos.x, mPos.y);
            snprintf(buf, sizeof(buf), "HIRE COMBAT SUPPORT DRONE (NOW: %d) - 210 COINS", g_HiredDrones);
            DrawMenuButton(253, sx, 240, 540, 46, buf, {0.95f, 0.65f, 0.15f}, mPos.x, mPos.y);
        } else if (g_ShopTab == 6) {
            // 5 новых скинов на оружие (Blaze Fire, Dragon Lore, Hyper Beast, Asiimov, Fade)
            for (int sk = 4; 8 >= sk; ++sk) {
                snprintf(buf, sizeof(buf), g_UnlockedSkins[sk] ? "SKIN: %s [EQUIP]" : "SKIN: %s - 120 COINS", GetSkinName(sk));
                DrawMenuButton(260 + sk, sx, 118 + (sk - 4) * 42, 520, 38, buf, GetWeaponSkinColor(sk), mPos.x, mPos.y);
            }
            // 4 ножа CS:GO + переключение 4 скинов для каждого ножа
            const char* kNames[4] = {"BUTTERFLY KNIFE", "M9 BAYONET", "FLIP KNIFE", "STILETTO KNIFE"};
            for (int k = 0; 4 > k; ++k) {
                snprintf(buf, sizeof(buf), g_OwnedKnives[k] ? "KNIFE: %s (SKIN %d/4) [CYCLE SKIN]" : "BUY %s - 250 COINS", kNames[k], g_KnifeSkins[k] + 1);
                DrawMenuButton(270 + k, sx, 336 + k * 42, 520, 38, buf, {0.95f, 0.35f, 0.75f}, mPos.x, mPos.y);
            }
        }

        DrawMenuButton(26, sx, 515, 240, 44, "<-- BACK", {0.95f, 0.25f, 0.25f}, mPos.x, mPos.y);
        DrawShopShowcase(0.016f);
        DrawHUDText((float)(g_Width * 3 / 4 - 130), (float)(g_Height - 80), "3D AGENT & LOADOUT PREVIEW", {0.25f, 0.90f, 1.0f});
    }
    else if (g_AppState == STATE_SETTINGS) {
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(0.03f, 0.05f, 0.09f, 0.88f);
        glBegin(GL_QUADS); glVertex2i(0, 0); glVertex2i(g_Width, 0); glVertex2i(g_Width, g_Height); glVertex2i(0, g_Height); glEnd();
        glDisable(GL_BLEND);
        int sx = g_Width / 2 - 220;
        DrawHUDText((float)sx, 110.0f, "BLASTLINE // SYSTEM SETTINGS", {0.15f, 0.92f, 1.0f});
        snprintf(buf, sizeof(buf), "MASTER VOLUME: %d%% (REAL AUDIO)", (int)(g_MasterVolume * 100.0f));
        DrawMenuButton(10, sx, 160, 440, 48, buf, {0.15f, 0.85f, 0.45f}, mPos.x, mPos.y);
        snprintf(buf, sizeof(buf), "GRAPHICS QUALITY: %s", (g_GraphicsQuality == 0) ? "LOW" : ((g_GraphicsQuality == 1) ? "MEDIUM" : "ULTRA"));
        DrawMenuButton(11, sx, 225, 440, 48, buf, {0.95f, 0.65f, 0.15f}, mPos.x, mPos.y);
        snprintf(buf, sizeof(buf), "MOUSE SENSITIVITY: %.2f", g_MouseSens);
        DrawMenuButton(12, sx, 290, 440, 48, buf, {0.25f, 0.80f, 1.0f}, mPos.x, mPos.y);
        snprintf(buf, sizeof(buf), "CAMERA FOV: %d DEG", (int)g_PlayerFOV);
        DrawMenuButton(13, sx, 355, 440, 48, buf, {0.80f, 0.50f, 1.0f}, mPos.x, mPos.y);
        DrawMenuButton(14, sx, 440, 440, 50, "<-- BACK", {0.95f, 0.25f, 0.25f}, mPos.x, mPos.y);
    } else if (g_AppState == STATE_PLAYING) {
        // Экранные эффекты из Garry's Mod (виньетка, цветовой тинт, вспышка флешки 3.4 сек и урон)
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        if (g_FlashBlindTimer > 0.0f) {
            float alpha = std::min(1.0f, g_FlashBlindTimer / 1.2f);
            glColor4f(1.0f, 1.0f, 1.0f, alpha);
            glBegin(GL_QUADS); glVertex2i(0, 0); glVertex2i(g_Width, 0); glVertex2i(g_Width, g_Height); glVertex2i(0, g_Height); glEnd();
        }
        if (g_DamageFlash > 0.0f) {
            glColor4f(0.95f, 0.1f, 0.1f, g_DamageFlash * 0.45f);
            glBegin(GL_QUADS); glVertex2i(0, 0); glVertex2i(g_Width, 0); glVertex2i(g_Width, g_Height); glVertex2i(0, g_Height); glEnd();
        }
        // Тёмная виньетка Garry's Mod по краям экрана
        glColor4f(0.0f, 0.0f, 0.0f, 0.24f);
        glBegin(GL_QUADS);
        glVertex2i(0, 0); glVertex2i(g_Width, 0); glVertex2i(g_Width, 28); glVertex2i(0, 28);
        glVertex2i(0, g_Height - 28); glVertex2i(g_Width, g_Height - 28); glVertex2i(g_Width, g_Height); glVertex2i(0, g_Height);
        glEnd();
        glDisable(GL_BLEND);

        // Оптический прицел AWP на ПКМ
        int cx = g_Width / 2, cy = g_Height / 2;
        if (g_IsAiming && g_WeaponMode == 5 && g_MountedVehicleIdx == -1) {
            glColor3f(0.0f, 0.0f, 0.0f);
            glBegin(GL_QUADS);
            glVertex2i(0, 0); glVertex2i(cx - 260, 0); glVertex2i(cx - 260, g_Height); glVertex2i(0, g_Height);
            glVertex2i(cx + 260, 0); glVertex2i(g_Width, 0); glVertex2i(g_Width, g_Height); glVertex2i(cx + 260, g_Height);
            glEnd();
            glColor3f(0.95f, 0.15f, 0.15f); glLineWidth(2.0f);
            glBegin(GL_LINES);
            glVertex2i(cx - 260, cy); glVertex2i(cx + 260, cy); glVertex2i(cx, cy - 260); glVertex2i(cx, cy + 260);
            glEnd();
        } else if (!g_PlayerDying) {
            glColor3f(0.0f, 0.95f, 1.0f); glLineWidth(2.0f);
            glBegin(GL_LINES); glVertex2i(cx - 12, cy); glVertex2i(cx + 12, cy); glVertex2i(cx, cy - 12); glVertex2i(cx, cy + 12); glEnd();
        }
        if (g_PlayerDying) {
            snprintf(buf, sizeof(buf), "YOU WERE ELIMINATED! RESTARTING LEVEL IN %.1f SEC...", std::max(0.0f, g_PlayerDeathTimer));
            DrawHUDText((float)(g_Width / 2 - 240), (float)(g_Height / 2), buf, {1.0f, 0.25f, 0.25f});
        }
        if (g_LevelCleared) {
            snprintf(buf, sizeof(buf), "LEVEL CLEARED! +%d COINS! LOADING LEVEL %d...", g_LastRewardCoins, g_CurrentLevel);
            DrawHUDText((float)(g_Width / 2 - 230), (float)(g_Height / 2 - 40), buf, {0.15f, 0.95f, 0.45f});
        }

        // Цифровой спидометр (до 100 KM/H) при езде на электросамокате или полёте
        if (g_MountedVehicleIdx >= 0 && (int)g_Vehicles.size() > g_MountedVehicleIdx) {
            const Vehicle& v = g_Vehicles[g_MountedVehicleIdx];
            int spX = g_Width / 2 - 140, spY = g_Height - 115;
            glColor3f(0.08f, 0.08f, 0.12f);
            glBegin(GL_QUADS); glVertex2i(spX, spY); glVertex2i(spX + 280, spY); glVertex2i(spX + 280, spY + 42); glVertex2i(spX, spY + 42); glEnd();
            int fillW = (int)(272 * std::min(1.0f, v.speedKmh / 100.0f));
            glColor3f(0.98f, 0.20f, 0.68f);
            glBegin(GL_QUADS); glVertex2i(spX + 4, spY + 26); glVertex2i(spX + 4 + fillW, spY + 26); glVertex2i(spX + 4 + fillW, spY + 38); glVertex2i(spX + 4, spY + 38); glEnd();
            snprintf(buf, sizeof(buf), "SPEED: %d / 100 KM/H   [E] EXIT", (int)v.speedKmh);
            DrawHUDText((float)(spX + 12), (float)(spY + 20), buf, {1.0f, 1.0f, 1.0f});
        }

        int barX = 24, barY = g_Height - 54, barW = 240, barH = 22;
        glColor3f(0.10f, 0.12f, 0.16f);
        glBegin(GL_QUADS); glVertex2i(barX - 2, barY - 2); glVertex2i(barX + barW + 2, barY - 2); glVertex2i(barX + barW + 2, barY + barH + 2); glVertex2i(barX - 2, barY + barH + 2); glEnd();
        int hpFill = (int)(barW * (g_PlayerHP / std::max(1.0f, g_PlayerMaxHP)));
        glColor3f(g_PlayerHP > 25.0f ? 0.1f : 0.95f, g_PlayerHP > 25.0f ? 0.85f : 0.2f, 0.35f);
        glBegin(GL_QUADS); glVertex2i(barX, barY); glVertex2i(barX + hpFill, barY); glVertex2i(barX + hpFill, barY + barH); glVertex2i(barX, barY + barH); glEnd();
        if (g_PlayerArmor > 0.0f) {
            int armFill = (int)(barW * std::min(1.0f, g_PlayerArmor / 150.0f));
            glColor3f(0.20f, 0.65f, 1.0f);
            glBegin(GL_QUADS); glVertex2i(barX, barY - 12); glVertex2i(barX + armFill, barY - 12); glVertex2i(barX + armFill, barY - 4); glVertex2i(barX, barY - 4); glEnd();
        }
        snprintf(buf, sizeof(buf), "HP: %d/%d  |  ARMOR: %d  |  [E] RIDE/USE", (int)g_PlayerHP, (int)g_PlayerMaxHP, (int)g_PlayerArmor);
        DrawHUDText((float)barX, (float)(barY - 20), buf, {1.0f, 1.0f, 1.0f});

        int w = g_WeaponMode;
        if (w >= 1 && 7 >= w) {
            snprintf(buf, sizeof(buf), "%s  |  AMMO: %d/%d [R]  |  [F] INSPECT", GetWeaponName(w), g_ClipAmmo[w], g_ReserveAmmo[w]);
        } else if (w == 8) {
            snprintf(buf, sizeof(buf), "%s  |  [F] CS:GO INSPECT  |  [B] SHOP", GetWeaponName(w));
        } else {
            snprintf(buf, sizeof(buf), "%s (COUNT: %d)  |  [G] CYCLE TYPE", GetWeaponName(w), g_GrenadeCounts[g_SelectedGrenade]);
        }
        DrawHUDText((float)(g_Width - 650), (float)(g_Height - 36), buf, {0.25f, 0.90f, 1.0f});

        if (g_GameMode == 1) {
            snprintf(buf, sizeof(buf), "LVL %d/%d | COINS: %d | TRUE GOLD: %s | ENEMIES: %d | [B] SHOP [ESC] PAUSE",
                     g_CurrentLevel, MAX_LEVELS, g_Coins, g_TrueGoldFound ? "COLLECTED!" : "SEARCHING...", aliveDrones + aliveEnemies);
        } else {
            snprintf(buf, sizeof(buf), "SANDBOX | [Q] GMOD SPAWN MENU | [E] RIDE VEHICLE | [X] CYCLE MAT: %s", GetMaterialName(g_BuildMaterial));
        }
        DrawHUDText(20.0f, 32.0f, buf, {0.98f, 0.82f, 0.18f});

        // МЕНЮ СПАВНА GARRY'S MOD ПО КЛАВИШЕ Q В SANDBOX
        if (g_GameMode == 2 && g_GModSpawnMenuOpen) {
            int gx = g_Width / 2 - 360, gy = g_Height / 2 - 220;
            glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glColor4f(0.05f, 0.08f, 0.14f, 0.92f);
            glBegin(GL_QUADS); glVertex2i(gx, gy); glVertex2i(gx + 720, gy); glVertex2i(gx + 720, gy + 440); glVertex2i(gx, gy + 440); glEnd();
            glDisable(GL_BLEND);

            DrawHUDText((float)(gx + 20), (float)(gy + 32), "GARRY'S MOD // SANDBOX SPAWN MENU [Q]", {0.15f, 0.92f, 1.0f});
            DrawMenuButton(300, gx + 20, gy + 50, 210, 38, "1. BLOCKS", (g_GModTab == 0) ? Color3{0.15f, 0.9f, 0.5f} : Color3{0.3f, 0.5f, 0.8f}, mPos.x, mPos.y);
            DrawMenuButton(301, gx + 245, gy + 50, 210, 38, "2. NPCs & DRONES", (g_GModTab == 1) ? Color3{0.15f, 0.9f, 0.5f} : Color3{0.3f, 0.5f, 0.8f}, mPos.x, mPos.y);
            DrawMenuButton(302, gx + 470, gy + 50, 230, 38, "3. VEHICLES & SCOOTER", (g_GModTab == 2) ? Color3{0.98f, 0.25f, 0.68f} : Color3{0.3f, 0.5f, 0.8f}, mPos.x, mPos.y);

            if (g_GModTab == 0) {
                for (int b = 1; 11 >= b; ++b) {
                    int col = (b - 1) % 3, row = (b - 1) / 3;
                    DrawMenuButton(400 + b, gx + 20 + col * 230, gy + 105 + row * 54, 215, 44, GetMaterialName((uint8_t)b), {0.25f, 0.80f, 1.0f}, mPos.x, mPos.y);
                }
            } else if (g_GModTab == 1) {
                DrawMenuButton(501, gx + 20, gy + 110, 320, 48, "SPAWN ENEMY SOLDIER", {0.95f, 0.22f, 0.22f}, mPos.x, mPos.y);
                DrawMenuButton(502, gx + 360, gy + 110, 320, 48, "SPAWN FRIENDLY RECON NPC", {0.15f, 0.75f, 1.0f}, mPos.x, mPos.y);
                DrawMenuButton(503, gx + 20, gy + 170, 320, 48, "SPAWN FRIENDLY HEAVY MERC", {0.15f, 0.90f, 0.55f}, mPos.x, mPos.y);
                DrawMenuButton(504, gx + 360, gy + 170, 320, 48, "SPAWN ENEMY COMBAT DRONE", {0.95f, 0.45f, 0.15f}, mPos.x, mPos.y);
                DrawMenuButton(505, gx + 20, gy + 230, 320, 48, "SPAWN FRIENDLY DRONE", {0.25f, 0.85f, 1.0f}, mPos.x, mPos.y);
            } else if (g_GModTab == 2) {
                DrawMenuButton(601, gx + 20, gy + 110, 660, 54, "SPAWN POTUZHNOLET (FLYING JET)", {0.95f, 0.65f, 0.12f}, mPos.x, mPos.y);
                DrawMenuButton(602, gx + 20, gy + 178, 660, 54, "SPAWN FLYING RUST COW (КОРОВА ИЗ RUST)", {0.90f, 0.85f, 0.78f}, mPos.x, mPos.y);
                DrawMenuButton(603, gx + 20, gy + 246, 660, 54, "SPAWN BLACK-PINK E-SCOOTER (100 KM/H + STUNTS)", {0.98f, 0.20f, 0.68f}, mPos.x, mPos.y);
            }
        }
    }
    glEnable(GL_FOG); glEnable(GL_DEPTH_TEST);
}
void HandleMenuClick(int mx, int my) {
    DWORD now = GetTickCount();
    for (const auto& btn : g_ActiveButtons) {
        if (mx >= btn.x && (btn.x + btn.w) >= mx && my >= btn.y && (btn.y + btn.h) >= my) {
            bool isDoubleClick = (btn.id == g_LastClickedBtnId && 450 >= (now - g_LastClickTime));
            g_LastClickedBtnId = btn.id;
            g_LastClickTime = now;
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
            // GMod Spawn Menu
            else if (btn.id >= 300 && 302 >= btn.id) { g_GModTab = btn.id - 300; }
            else if (btn.id >= 401 && 411 >= btn.id) { SpawnGModEntity(0, btn.id - 400); g_BuildMaterial = (uint8_t)(btn.id - 400); }
            else if (btn.id >= 501 && 505 >= btn.id) { SpawnGModEntity(1, btn.id - 500); }
            else if (btn.id >= 601 && 603 >= btn.id) { SpawnGModEntity(2, btn.id - 600); }
            else if (btn.id >= 100 && 106 >= btn.id) { g_ShopTab = btn.id - 100; g_SelectedShopItem = 0; }
            else if (btn.id >= 201 && 206 >= btn.id) {
                int wIdx = btn.id - 199; // 2=AK47, 3=M4A4, 4=M4A1-S, 5=AWP, 6=M32, 7=Railgun
                int costs[8] = {0, 0, 220, 240, 260, 400, 180, 380};
                g_WeaponMode = wIdx; // 1-й клик: предпросмотр на 3D-агенте
                if (isDoubleClick && !g_OwnedWeapons[wIdx] && g_Coins >= costs[wIdx]) {
                    g_Coins -= costs[wIdx]; g_OwnedWeapons[wIdx] = true; RefillAllAmmo(); SaveProgress();
                }
            } else if (btn.id == 207) {
                if (isDoubleClick && g_Coins >= 120) { g_Coins -= 120; g_RifleLevel++; SaveProgress(); }
            } else if (btn.id >= 211 && 214 >= btn.id) {
                int aIdx = btn.id - 210;
                int aCost[5] = {0, 90, 110, 130, 100};
                if (g_OwnedAttachments[aIdx]) { g_EquippedAttachment = aIdx; SaveProgress(); }
                else if (isDoubleClick && g_Coins >= aCost[aIdx]) { g_Coins -= aCost[aIdx]; g_OwnedAttachments[aIdx] = true; g_EquippedAttachment = aIdx; RefillAllAmmo(); SaveProgress(); }
            } else if (btn.id >= 221 && 224 >= btn.id) {
                int gIdx = btn.id - 221;
                int gCost[4] = {40, 55, 45, 45};
                g_SelectedGrenade = gIdx; // 1-й клик: показать гранату на агенте
                if (isDoubleClick && g_Coins >= gCost[gIdx]) { g_Coins -= gCost[gIdx]; g_GrenadeCounts[gIdx] += 2; SaveProgress(); }
            } else if (btn.id >= 231 && 233 >= btn.id) {
                int tier = btn.id - 230;
                int arCost[4] = {0, 80, 180, 320};
                int prevT = g_ArmorTier; g_ArmorTier = tier; // Предпросмотр брони на агенте
                if (isDoubleClick && g_Coins >= arCost[tier]) { g_Coins -= arCost[tier]; g_PlayerArmor = tier * 50.0f; SaveProgress(); }
                else if (!isDoubleClick) g_ArmorTier = prevT;
            }
            else if (btn.id == 241) {
                if (isDoubleClick && g_Coins >= 40) { g_Coins -= 40; RefillAllAmmo(); SaveProgress(); }
            } else if (btn.id == 251 && isDoubleClick && g_Coins >= 140) { g_Coins -= 140; g_HiredRecons++; SaveProgress(); }
            else if (btn.id == 252 && isDoubleClick && g_Coins >= 180) { g_Coins -= 180; g_HiredHeavies++; SaveProgress(); }
            else if (btn.id == 253 && isDoubleClick && g_Coins >= 210) { g_Coins -= 210; g_HiredDrones++; SaveProgress(); }
            else if (btn.id >= 264 && 268 >= btn.id) {
                int sk = btn.id - 260; g_SelectedShopItem = sk;
                if (g_UnlockedSkins[sk]) { g_SelectedSkin = sk; SaveProgress(); }
                else if (isDoubleClick && g_Coins >= 120) { g_Coins -= 120; g_UnlockedSkins[sk] = true; g_SelectedSkin = sk; SaveProgress(); }
            } else if (btn.id >= 270 && 273 >= btn.id) {
                int k = btn.id - 270; g_SelectedShopItem = 9 + k; g_SelectedKnife = k;
                if (g_OwnedKnives[k]) { g_KnifeSkins[k] = (g_KnifeSkins[k] + 1) % 4; SaveProgress(); }
                else if (isDoubleClick && g_Coins >= 250) { g_Coins -= 250; g_OwnedKnives[k] = true; SaveProgress(); }
            } else if (btn.id == 26) { g_AppState = g_PrevState; }
            else if (btn.id == 10) { g_MasterVolume += 0.25f; if (g_MasterVolume > 1.05f) g_MasterVolume = 0.0f; ApplyMasterVolume(); }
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
                g_MouseLeftDown = false; g_IsAiming = false;
                if (g_GModSpawnMenuOpen) { g_GModSpawnMenuOpen = false; ShowCursor(FALSE); return 0; }
                if (g_AppState == STATE_PLAYING) { g_AppState = STATE_PAUSE; ShowCursor(TRUE); }
                else if (g_AppState == STATE_PAUSE) { g_AppState = STATE_PLAYING; ShowCursor(FALSE); }
                else if (g_AppState == STATE_SETTINGS || g_AppState == STATE_SHOP) { g_AppState = g_PrevState; }
                else { SaveProgress(); g_Running = false; PostQuitMessage(0); }
                return 0;
            }
            if (g_AppState == STATE_PLAYING && !g_PlayerDying) {
                if (wParam == 'Q' && g_GameMode == 2) {
                    g_GModSpawnMenuOpen = !g_GModSpawnMenuOpen;
                    ShowCursor(g_GModSpawnMenuOpen ? TRUE : FALSE);
                    return 0;
                }
                if (wParam == 'E') {
                    if (g_MountedVehicleIdx >= 0) { g_MountedVehicleIdx = -1; g_PlayerPos.y += 1.2f; }
                    else {
                        for (size_t i = 0; g_Vehicles.size() > i; ++i) {
                            Vec3 diff = g_Vehicles[i].pos - g_PlayerPos;
                            if (4.5f * 4.5f >= diff.x * diff.x + diff.y * diff.y + diff.z * diff.z) { g_MountedVehicleIdx = (int)i; break; }
                        }
                    }
                }
                if (wParam == 'F') { g_InspectAnim = 1.8f; PlaySynthSound(SND_KNIFE); }
                if (wParam == 'R' && g_MountedVehicleIdx == -1) StartReload();
                if (wParam == 'G') { g_SelectedGrenade = (g_SelectedGrenade + 1) % 4; g_WeaponMode = 9; }
                if (wParam == 'B') { g_MouseLeftDown = false; g_IsAiming = false; g_PrevState = STATE_PAUSE; g_AppState = STATE_SHOP; ShowCursor(TRUE); }
                if (wParam == 'M') { g_GameMode = (g_GameMode == 1) ? 2 : 1; LoadCurrentModeWorld(); }
                if (wParam == 'T') g_FastTime = !g_FastTime;
                if (wParam == 'V') g_ThirdPerson = !g_ThirdPerson;
                if (wParam == 'X') g_BuildMaterial = (g_BuildMaterial >= LAMP) ? GROUND : (g_BuildMaterial + 1);

                if (wParam >= '1' && '9' >= wParam) {
                    int slot = (int)(wParam - '0');
                    if (slot == 1 || slot == 8 || slot == 9 || g_OwnedWeapons[slot] || g_GameMode == 2) {
                        g_WeaponMode = slot;
                        g_IsReloading = false;
                        g_IsAiming = false;
                        if (slot == 8) {
                            g_DrawAnim = 0.85f;
                            PlaySynthSound(SND_KNIFE);
                        }
                    }
                }
            }
            return 0;
        case WM_KEYUP:
            if (256 > wParam) g_Keys[wParam] = false;
            return 0;
        case WM_LBUTTONDOWN:
            g_MouseLeftDown = true;
            if (g_AppState != STATE_PLAYING || g_GModSpawnMenuOpen) HandleMenuClick(LOWORD(lParam), HIWORD(lParam));
            else if (!g_PlayerDying && g_MountedVehicleIdx == -1) { FireWeapon(); g_AutoFireCooldown = 0.11f; }
            return 0;
        case WM_LBUTTONUP:
            g_MouseLeftDown = false;
            return 0;
        case WM_RBUTTONDOWN:
            if (g_AppState == STATE_PLAYING && !g_PlayerDying && !g_GModSpawnMenuOpen && g_MountedVehicleIdx == -1) {
                if (g_GameMode == 2) {
                    Vec3 eye = {g_PlayerPos.x, g_PlayerPos.y + 1.62f, g_PlayerPos.z};
                    RayHit hit = CastVoxelRay(eye, GetForwardVector(), 45.0f);
                    if (hit.hit) {
                        int bx = hit.x + hit.nx, by = hit.y + hit.ny, bz = hit.z + hit.nz;
                        if (InBounds(bx, by, bz) && g_World[bx][by][bz] == AIR) { g_World[bx][by][bz] = g_BuildMaterial; g_MeshDirty = true; PlaySynthSound(SND_BUILD); }
                    }
                } else {
                    g_IsAiming = true;
                }
            }
            return 0;
        case WM_RBUTTONUP:
            g_IsAiming = false;
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    LoadProgress();
    ApplyMasterVolume();

    WNDCLASSW wc = {0};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = L"BLASTLINEv5FullscreenClass";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassW(&wc);

    g_Width = GetSystemMetrics(SM_CXSCREEN);
    g_Height = GetSystemMetrics(SM_CYSCREEN);

    g_Hwnd = CreateWindowExW(
        0, L"BLASTLINEv5FullscreenClass", L"BLASTLINE v5.0 [GMod + CS:GO Ultimate]",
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
        if (g_AppState == STATE_PLAYING && !g_PlayerDying && !g_GModSpawnMenuOpen && GetForegroundWindow() == g_Hwnd) {
            RECT rect;
            GetClientRect(g_Hwnd, &rect);
            POINT center = {(rect.right - rect.left) / 2, (rect.bottom - rect.top) / 2};
            POINT mousePos;
            GetCursorPos(&mousePos);
            ScreenToClient(g_Hwnd, &mousePos);

            float sensScale = (g_IsAiming && g_WeaponMode == 5) ? 0.35f : 1.0f;
            float dx = (float)(mousePos.x - center.x);
            float dy = (float)(mousePos.y - center.y);
            g_Yaw -= dx * g_MouseSens * sensScale;
            g_Pitch = std::clamp(g_Pitch - dy * g_MouseSens * sensScale, -89.0f, 89.0f);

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
    SaveProgress();
    if (g_Sock != INVALID_SOCKET) closesocket(g_Sock);
    WSACleanup();
    wglMakeCurrent(NULL, NULL);
    wglDeleteContext(hrc);
    ReleaseDC(g_Hwnd, hdc);
    return 0;
}
