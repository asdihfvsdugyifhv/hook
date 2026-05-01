#pragma once
#include <windows.h>
#include <stdint.h>

#define MAX_PLAYERS 128
#define HOOK_SHARED_MEM_NAME "Local\\HookSharedMem"

struct Vec3 {
    float x, y, z;
};

struct Vec2 {
    float x, y;
};

struct PlayerData {
    bool active;
    char name[32];
    Vec3 pos;
    Vec3 last_pos;
    float height;
    float width;
    bool is_friend;
    int uuid_version;
    int entity_id;
    bool is_sneaking;
};

struct SharedData {
    uint32_t player_count;
    PlayerData players[MAX_PLAYERS];
    
    // MVP matrix (modelview * projection, pre-multiplied in the DLL)
    float mvp_matrix[16];
    
    // Camera render position
    Vec3 render_pos;
    
    // Viewport dimensions
    int viewport_width;
    int viewport_height;
    
    // Partial ticks for interpolation
    float partial_ticks;
    
    // Flags
    bool matrices_valid;
    
    // User Settings
    struct Settings {
        // Visuals
        bool esp_2d;
        bool esp_3d;
        float esp_color[4];

        // AutoClicker
        bool clicker_enabled;
        bool clicker_hold;
        bool clicker_break;
        float clicker_min_cps;
        float clicker_max_cps;
        float clicker_break_delay_min;
        float clicker_break_delay_max;

        // Reach
        bool reach_enabled;
        float reach_distance;
        float reach_chance;

        // JumpReset
        bool jump_reset_enabled;
        float jump_reset_chance;
        float jump_reset_accuracy;

        // AimAssist
        bool aim_enabled;
        bool aim_mouse_down;
        bool aim_check_break;
        float aim_speed;
        float aim_angle;
        float aim_distance;

        // Block ESP
        bool block_esp_enabled;
        bool block_esp_diamonds;
        bool block_esp_gold;
        bool block_esp_iron;
        bool block_esp_coal;
        float block_esp_range;
    } settings;
    
    // Found blocks (for rendering)
    struct BlockData {
        int x, y, z;
        uint32_t type; // 0=Diamond, 1=Gold, etc.
    } blocks[256];
    uint32_t block_count;

    char last_log[256];
    uint32_t log_sequence;
};
