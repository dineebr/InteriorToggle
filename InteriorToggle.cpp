// InteriorToggle.asi - GTA San Andreas 1.0 - F12 alterna mundo normal / interiores
#include <windows.h>
#include <cstdint>

struct Vec { float x, y, z; };

// Interior renderizado (1 a 18); PageUp/PageDown trocam dentro do jogo
static int interiorId = 3;

// Enderecos da versao 1.0
static int&     currArea  = *reinterpret_cast<int*>(0xB72914);
static uint8_t& userPause = *reinterpret_cast<uint8_t*>(0xB7CB49);
typedef void (__cdecl *AreaFn)(int);
typedef void (__cdecl *PosFn)(const Vec*);
typedef void (__cdecl *VoidFn)();
static VoidFn originalProcess;
static bool   keyWasDown[3] = {};

// Muda somente a area renderizada; a posicao do jogador nao e alterada
static void SetArea(int area)
{
    uint8_t* ped = *reinterpret_cast<uint8_t**>(0xB6F5F0);
    if (!ped) return;
    currArea = area;
    ped[0x2F] = static_cast<uint8_t>(area);                  // CJ continua visivel
    if (*reinterpret_cast<uint32_t*>(ped + 0x46C) & 0x100) { // e o veiculo dele tambem
        uint8_t* vehicle = *reinterpret_cast<uint8_t**>(ped + 0x58C);
        if (vehicle) vehicle[0x2F] = static_cast<uint8_t>(area);
    }
    reinterpret_cast<AreaFn>(0x4094B0)(area);                // RemoveBuildingsNotInArea
    uint8_t* matrix = *reinterpret_cast<uint8_t**>(ped + 0x14);
    Vec pos = *reinterpret_cast<Vec*>(matrix ? matrix + 0x30 : ped + 0x4);
    reinterpret_cast<PosFn>(0x40ED80)(&pos);                 // LoadSceneCollision
    reinterpret_cast<PosFn>(0x40EB70)(&pos);                 // LoadScene
}

// true apenas no quadro em que a tecla foi apertada
static bool Pressed(int key, int slot)
{
    bool down = (GetAsyncKeyState(key) & 0x8000) != 0;
    bool hit = down && !keyWasDown[slot];
    keyWasDown[slot] = down;
    return hit;
}

// Roda na thread principal do jogo, uma vez por quadro
static void __cdecl HookedProcess()
{
    originalProcess();
    bool f12  = Pressed(VK_F12, 0);
    bool next = Pressed(VK_PRIOR, 1);   // PageUp
    bool prev = Pressed(VK_NEXT, 2);    // PageDown

    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    if (userPause || pid != GetCurrentProcessId()) return;

    if (f12) SetArea(currArea == 0 ? interiorId : 0);
    else if (currArea != 0 && (next || prev)) {
        interiorId = next ? interiorId % 18 + 1 : (interiorId + 16) % 18 + 1;
        SetArea(interiorId);
    }
}

static void Install()
{
    uint32_t version = *reinterpret_cast<uint32_t*>(0x82457C);
    uint8_t* call = reinterpret_cast<uint8_t*>(0x53E981);   // call CGame::Process
    if ((version != 0x94BF && version != 0x94FF) || *call != 0xE8) {
        MessageBoxA(nullptr, "Requer GTA San Andreas versao 1.0.", "InteriorToggle", MB_ICONERROR);
        return;
    }
    int32_t* rel = reinterpret_cast<int32_t*>(call + 1);
    originalProcess = reinterpret_cast<VoidFn>(call + 5 + *rel); // preserva hooks de outros mods
    DWORD old;
    VirtualProtect(rel, 4, PAGE_EXECUTE_READWRITE, &old);
    *rel = static_cast<int32_t>(reinterpret_cast<uint8_t*>(&HookedProcess) - (call + 5));
    VirtualProtect(rel, 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), call, 5);
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        Install();
    }
    return TRUE;
}
