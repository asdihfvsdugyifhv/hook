#pragma once
#include <jni.h>
#include <vector>
#include <string>
#include "../shared/shared_defs.h"

struct Rotation { float yaw, pitch; };

struct Mappings {
    const char* Minecraft;
    const char* getMinecraft;
    const char* getMinecraftSig;
    const char* theWorld;
    const char* theWorldSig;
    const char* thePlayer;
    const char* thePlayerSig;
    const char* timer;
    const char* timerSig;
    
    const char* World;
    const char* loadedEntityList;
    const char* loadedEntityListSig;
    
    const char* Entity;
    const char* posX;
    const char* posY;
    const char* posZ;
    const char* prevPosX;
    const char* prevPosY;
    const char* prevPosZ;
    const char* rotationYaw;
    const char* rotationPitch;
    const char* getUniqueID;
    const char* getUniqueIDSig;
    const char* getName;
    const char* getNameSig;
    const char* getEntityId;
    const char* getEntityIdSig;
    
    const char* EntityPlayer;
    
    const char* Timer;
    const char* renderPartialTicks;
    
    const char* ActiveRenderInfo;
    const char* MODELVIEW;
    const char* PROJECTION;
    const char* getRenderItem;
    const char* getRenderItemSig;
    const char* RenderItem;
    const char* renderItemIntoGUI;
    const char* renderItemIntoGUISig;
    
    const char* getEquipmentInSlot;
    const char* getEquipmentInSlotSig;

    const char* isSneaking;
    const char* isSneakingSig;

    const char* clickMouse;
    const char* rightClickMouse;
    const char* playerController;
    const char* PlayerController;
    const char* getBlockReachDistance;
    const char* jump;
    const char* hurtTime;
};

class SDK {
public:
    static bool Initialize(JNIEnv* env);
    static jclass FindClassDynamic(JNIEnv* env, const char* name);
    static jobject GetMinecraft(JNIEnv* env);
    static jobject GetWorld(JNIEnv* env, jobject mc);
    static jobject GetPlayer(JNIEnv* env, jobject mc);
    static std::vector<jobject> GetPlayers(JNIEnv* env, jobject world);
    static Vec3 GetEntityPos(JNIEnv* env, jobject entity);
    static Vec3 GetEntityPrevPos(JNIEnv* env, jobject entity);
    static std::string GetEntityName(JNIEnv* env, jobject entity);
    static Rotation GetEntityRot(JNIEnv* env, jobject entity);
    static int GetEntityId(JNIEnv* env, jobject entity);
    static bool GetMatrices(JNIEnv* env, float* mvp, Vec3* renderPos);
    static float GetPartialTicks(JNIEnv* env, jobject mc);
    static int GetUUIDVersion(JNIEnv* env, jobject entity);
    static bool IsPlayer(JNIEnv* env, jobject entity);
    static bool IsSneaking(JNIEnv* env, jobject entity);
    
    // New Native Item Rendering API
    static jobject GetRenderItem(JNIEnv* env, jobject mc);
    static jobject GetEquipmentInSlot(JNIEnv* env, jobject player, int slot);
    static void RenderItemIntoGUI(JNIEnv* env, jobject renderItem, jobject itemStack, int x, int y);

    // Combat API
    static void ClickMouse(JNIEnv* env, jobject mc);
    static void RightClickMouse(JNIEnv* env, jobject mc);
    static void Jump(JNIEnv* env, jobject player);
    static void SetRotation(JNIEnv* env, jobject entity, float yaw, float pitch);
    static int GetHurtTime(JNIEnv* env, jobject entity);
    static float GetReachDistance(JNIEnv* env, jobject mc);

    static Mappings map;
    static bool isLunar;

    // JNI Cache (Public for optimization in DLL)
    static jclass mcClass;
    static jmethodID getMcMethod;
    static jfieldID worldField;
    static jfieldID playerField;
    static jfieldID entitiesField;
    static jfieldID timerField;
    static jfieldID playerControllerField;

    // Combat Cache
    static jmethodID clickMouseMethod;
    static jmethodID rightClickMouseMethod;
    static jclass playerControllerClass;
    static jmethodID getBlockReachDistanceMethod;
    static jmethodID jumpMethod;
    static jfieldID rotationYawField;
    static jfieldID rotationPitchField;
    static jfieldID hurtTimeField;

    // ActiveRenderInfo
    static jclass ariClass;
    static jfieldID mvField;
    static jfieldID projField;
    static jfieldID rpxField, rpyField, rpzField;
    static jmethodID floatGetMethod;
    
    static jclass playerClass;
    static jclass timerClass;
    static jfieldID partialTicksField;
    
    static jmethodID getUuidMethod;
    static jmethodID uuidVersionMethod;

    // Cached entity field IDs (looked up once, used every frame)
    static jfieldID posXF, posYF, posZF;
    static jfieldID prevXF, prevYF, prevZF;
    static jfieldID yawF, pitchF;
    
    // Cached list method IDs
    static jmethodID listSizeMethod;
    static jmethodID listGetMethod;
    
    // Item Rendering Cache
    static jmethodID getRenderItemMethod;
    static jclass renderItemClass;
    static jmethodID renderItemIntoGUIMethod;
    static jclass entityLivingBaseClass;
    static jmethodID getEquipmentInSlotMethod;
    static jmethodID getEntityIdMethod;
    static jmethodID getNameMethod;
    static jmethodID isSneakingMethod;
};
