#include <windows.h>
#include <thread>
#include <chrono>
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")
#include <gl/GL.h>
#pragma comment(lib, "opengl32.lib")
#include "MinHook.h"
#include "sdk.h"
#include "../shared/shared_defs.h"
#include <unordered_set>
#include <string>

SharedData* g_SharedData = nullptr;
HANDLE g_MapFile = nullptr;

// ---- OpenGL Hook ----
typedef BOOL(WINAPI* twglSwapBuffers)(HDC hDc);
twglSwapBuffers oWglSwapBuffers = nullptr;

GLuint g_FontBase = 0;

void BuildFont(HDC hdc) {
    if (g_FontBase != 0) return;
    g_FontBase = glGenLists(96);
    HFONT font = CreateFontA(-14, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, FF_DONTCARE | DEFAULT_PITCH, "Arial");
    HFONT oldFont = (HFONT)SelectObject(hdc, font);
    wglUseFontBitmapsA(hdc, 32, 96, g_FontBase);
    SelectObject(hdc, oldFont);
    DeleteObject(font);
}

void DrawString3D(const char* text, float x, float y, float z) {
    if (!g_FontBase) return;
    glRasterPos3f(x, y, z);
    glPushAttrib(GL_LIST_BIT);
    glListBase(g_FontBase - 32);
    glCallLists((GLsizei)strlen(text), GL_UNSIGNED_BYTE, text);
    glPopAttrib();
}

bool Project(const Vec3& world, float* mvp, int width, int height, Vec2& screen) {
    float x = world.x, y = world.y, z = world.z;
    float clipX = x * mvp[0] + y * mvp[4] + z * mvp[8] + mvp[12];
    float clipY = x * mvp[1] + y * mvp[5] + z * mvp[9] + mvp[13];
    float clipW = x * mvp[3] + y * mvp[7] + z * mvp[11] + mvp[15];

    if (clipW < 0.1f) return false;

    float ndcX = clipX / clipW;
    float ndcY = clipY / clipW;

    screen.x = (width / 2.0f) * (ndcX + 1.0f);
    screen.y = (height / 2.0f) * (1.0f - ndcY);
    return true;
}

BOOL WINAPI hwglSwapBuffers(HDC hDc) {
    BuildFont(hDc);

    if (g_SharedData && (g_SharedData->settings.esp_3d) && g_SharedData->matrices_valid) {
        glPushAttrib(GL_ALL_ATTRIB_BITS);
        glPushMatrix();
        
        // 3D Rendering logic
        glMatrixMode(GL_PROJECTION);
        glLoadMatrixf(g_SharedData->mvp_matrix);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();

        glDisable(GL_TEXTURE_2D);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_LIGHTING);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glLineWidth(2.0f);

        float* c = g_SharedData->settings.esp_color;

        for (uint32_t i = 0; i < g_SharedData->player_count; i++) {
            PlayerData& p = g_SharedData->players[i];
            if (!p.active) continue;

            float pt = g_SharedData->partial_ticks;
            Vec3 iPos;
            iPos.x = p.last_pos.x + (p.pos.x - p.last_pos.x) * pt;
            iPos.y = p.last_pos.y + (p.pos.y - p.last_pos.y) * pt;
            iPos.z = p.last_pos.z + (p.pos.z - p.last_pos.z) * pt;

            Vec3 rp = g_SharedData->render_pos;
            float dx = iPos.x - rp.x;
            float dy = iPos.y - rp.y;
            float dz = iPos.z - rp.z;

            float hw = p.width / 2.0f;
            float h = p.is_sneaking ? 1.54f : 1.8f;

            if (g_SharedData->settings.esp_3d) {
                float r = c[0], g = c[1], b = c[2], a = c[3];
                glColor4f(r, g, b, a);
                
                glBegin(GL_LINES);
                glVertex3f(dx - hw, dy, dz - hw); glVertex3f(dx + hw, dy, dz - hw);
                glVertex3f(dx + hw, dy, dz - hw); glVertex3f(dx + hw, dy, dz + hw);
                glVertex3f(dx + hw, dy, dz + hw); glVertex3f(dx - hw, dy, dz + hw);
                glVertex3f(dx - hw, dy, dz + hw); glVertex3f(dx - hw, dy, dz - hw);
                glVertex3f(dx - hw, dy + h, dz - hw); glVertex3f(dx + hw, dy + h, dz - hw);
                glVertex3f(dx + hw, dy + h, dz - hw); glVertex3f(dx + hw, dy + h, dz + hw);
                glVertex3f(dx + hw, dy + h, dz + hw); glVertex3f(dx - hw, dy + h, dz + hw);
                glVertex3f(dx - hw, dy + h, dz + hw); glVertex3f(dx - hw, dy + h, dz - hw);
                glVertex3f(dx - hw, dy, dz - hw); glVertex3f(dx - hw, dy + h, dz - hw);
                glVertex3f(dx + hw, dy, dz - hw); glVertex3f(dx + hw, dy + h, dz - hw);
                glVertex3f(dx + hw, dy, dz + hw); glVertex3f(dx + hw, dy + h, dz + hw);
                glVertex3f(dx - hw, dy, dz + hw); glVertex3f(dx - hw, dy + h, dz + hw);
                glEnd();
            }
        }
        
        glPopMatrix();
        glPopAttrib();
    }
    return oWglSwapBuffers(hDc);
}

void HookThread(HINSTANCE hinst) {

    // Connect to shared memory created by the injector
    g_MapFile = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, HOOK_SHARED_MEM_NAME);
    if (!g_MapFile) {
        printf("[!] Failed to open shared memory '%s' (error %lu)\n", HOOK_SHARED_MEM_NAME, GetLastError());
        return;
    }

    g_SharedData = (SharedData*)MapViewOfFile(g_MapFile, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SharedData));
    if (!g_SharedData) {
        printf("[!] Failed to map shared memory (error %lu)\n", GetLastError());
        return;
    }
    printf("[+] Shared Memory Linked OK (ptr=%p, size=%zu)\n", g_SharedData, sizeof(SharedData));

    JavaVM* jvm = nullptr;
    jsize jvmCount = 0;
    if (JNI_GetCreatedJavaVMs(&jvm, 1, &jvmCount) != JNI_OK || jvmCount == 0) {
        printf("[!] No JVM found\n");
        return;
    }
    printf("[+] Found JVM (%d)\n", (int)jvmCount);

    JNIEnv* env = nullptr;
    jvm->AttachCurrentThread((void**)&env, nullptr);
    printf("[+] Attached to Java Thread\n");

    // Initialize MinHook and hook OpenGL
    if (MH_Initialize() == MH_OK) {
        HMODULE hOpenGL = GetModuleHandleA("opengl32.dll");
        if (hOpenGL) {
            void* pWglSwapBuffers = (void*)GetProcAddress(hOpenGL, "wglSwapBuffers");
            if (pWglSwapBuffers) {
                MH_CreateHook(pWglSwapBuffers, &hwglSwapBuffers, (LPVOID*)&oWglSwapBuffers);
                MH_EnableHook(pWglSwapBuffers);
                printf("[+] Hooked wglSwapBuffers OK\n");
            }
        }
    }

    if (SDK::Initialize(env)) {
        timeBeginPeriod(1); // Set Windows timer resolution to 1ms
        while (!GetAsyncKeyState(VK_END)) {

            if (g_SharedData->player_count == 999) break;

            jobject mc = SDK::GetMinecraft(env);
            if (!mc) {
                g_SharedData->player_count = 0;
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                continue;
            }
            
            jobject world = SDK::GetWorld(env, mc);
            if (!world) {
                g_SharedData->player_count = 0;
                env->DeleteLocalRef(mc);
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                continue;
            }
            
            // FAST PATH (500 Hz)
            float pt = SDK::GetPartialTicks(env, mc);
            g_SharedData->partial_ticks = pt;
            
            jobject localPlayer = SDK::GetPlayer(env, mc);
            int localId = -1;
            if (localPlayer) {
                localId = SDK::GetEntityId(env, localPlayer);
                Vec3 pPos = SDK::GetEntityPos(env, localPlayer);
                Vec3 pPrev = SDK::GetEntityPrevPos(env, localPlayer);
                g_SharedData->render_pos.x = pPrev.x + (pPos.x - pPrev.x) * pt;
                g_SharedData->render_pos.y = pPrev.y + (pPos.y - pPrev.y) * pt; 
                g_SharedData->render_pos.z = pPrev.z + (pPos.z - pPrev.z) * pt;
                env->DeleteLocalRef(localPlayer);
            }
            
            bool matOk = SDK::GetMatrices(env, g_SharedData->mvp_matrix, nullptr);
            g_SharedData->matrices_valid = matOk;
            
            // Optimized Player Data Sync
            if (g_SharedData->settings.esp_2d || g_SharedData->settings.esp_3d) {
                auto players = SDK::GetPlayers(env, world);
                g_SharedData->player_count = 0;
                for (auto& pObj : players) {
                    if (!pObj) continue;
                    
                    int id = SDK::GetEntityId(env, pObj);
                    if (id == localId) { env->DeleteLocalRef(pObj); continue; }
                    
                    PlayerData& pd = g_SharedData->players[g_SharedData->player_count];
                    pd.pos = SDK::GetEntityPos(env, pObj);
                    pd.last_pos = SDK::GetEntityPrevPos(env, pObj);
                    pd.entity_id = id;
                    pd.is_sneaking = SDK::IsSneaking(env, pObj);
                    
                    // Only get name if needed or sparingly
                    std::string name = SDK::GetEntityName(env, pObj);
                    strncpy(pd.name, name.c_str(), sizeof(pd.name) - 1);
                    
                    pd.active = true;
                    pd.height = 1.8f;
                    pd.width = 0.6f;
                    pd.is_friend = false;
                    g_SharedData->player_count++;
                    env->DeleteLocalRef(pObj);
                    if (g_SharedData->player_count >= MAX_PLAYERS) break;
                }
            } else {
                g_SharedData->player_count = 0;
            }
            
            env->DeleteLocalRef(world);
            env->DeleteLocalRef(mc);
            
            // Sleep 5ms (200Hz) - Balances CPU usage with lower latency for external ESP
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        timeEndPeriod(1);
    }
    
    jvm->DetachCurrentThread();
    UnmapViewOfFile(g_SharedData);
    CloseHandle(g_MapFile);
    FreeLibraryAndExitThread(hinst, 0);
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        CreateThread(0, 0, (LPTHREAD_START_ROUTINE)HookThread, hinst, 0, 0);
    }
    return TRUE;
}
