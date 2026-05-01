#include "sdk.h"
#include <algorithm>
#include <string>
#include <jvmti.h>

// ---- Static member definitions ----
jclass SDK::mcClass = nullptr;
jmethodID SDK::getMcMethod = nullptr;
jfieldID SDK::worldField = nullptr;
jfieldID SDK::playerField = nullptr;
jfieldID SDK::entitiesField = nullptr;
jfieldID SDK::timerField = nullptr;

jclass SDK::ariClass = nullptr;
jfieldID SDK::mvField = nullptr;
jfieldID SDK::projField = nullptr;
jfieldID SDK::rpxField = nullptr;
jfieldID SDK::rpyField = nullptr;
jfieldID SDK::rpzField = nullptr;
jmethodID SDK::floatGetMethod = nullptr;

jclass SDK::playerClass = nullptr;
jclass SDK::timerClass = nullptr;
jfieldID SDK::partialTicksField = nullptr;

jmethodID SDK::getUuidMethod = nullptr;
jmethodID SDK::uuidVersionMethod = nullptr;

jfieldID SDK::posXF = nullptr;
jfieldID SDK::posYF = nullptr;
jfieldID SDK::posZF = nullptr;
jfieldID SDK::prevXF = nullptr;
jfieldID SDK::prevYF = nullptr;
jfieldID SDK::prevZF = nullptr;
jfieldID SDK::yawF = nullptr;
jfieldID SDK::pitchF = nullptr;

jmethodID SDK::listSizeMethod = nullptr;
jmethodID SDK::listGetMethod = nullptr;

jmethodID SDK::getRenderItemMethod = nullptr;
jclass SDK::renderItemClass = nullptr;
jmethodID SDK::renderItemIntoGUIMethod = nullptr;
jclass SDK::entityLivingBaseClass = nullptr;
jmethodID SDK::getEquipmentInSlotMethod = nullptr;
jmethodID SDK::getEntityIdMethod = nullptr;
jmethodID SDK::getNameMethod = nullptr;
jmethodID SDK::isSneakingMethod = nullptr;

jmethodID SDK::clickMouseMethod = nullptr;
jmethodID SDK::rightClickMouseMethod = nullptr;
jfieldID SDK::playerControllerField = nullptr;
jclass SDK::playerControllerClass = nullptr;
jmethodID SDK::getBlockReachDistanceMethod = nullptr;
jmethodID SDK::jumpMethod = nullptr;
jfieldID SDK::rotationYawField = nullptr;
jfieldID SDK::rotationPitchField = nullptr;
jfieldID SDK::hurtTimeField = nullptr;

Mappings SDK::map = {};
bool SDK::isLunar = false;

// ---- Dynamic class loader (needed for Lunar Client) ----
jclass SDK::FindClassDynamic(JNIEnv* env, const char* name) {
    jclass cls = env->FindClass(name);
    if (!env->ExceptionCheck() && cls) return cls;
    env->ExceptionClear();

    if (!mcClass) return nullptr;

    jclass classClass = env->FindClass("java/lang/Class");
    jmethodID getClassLoader = env->GetMethodID(classClass, "getClassLoader", "()Ljava/lang/ClassLoader;");
    jobject classLoader = env->CallObjectMethod(mcClass, getClassLoader);
    if (env->ExceptionCheck() || !classLoader) { env->ExceptionClear(); return nullptr; }

    std::string dottedName = name;
    std::replace(dottedName.begin(), dottedName.end(), '/', '.');

    jclass clClass = env->FindClass("java/lang/ClassLoader");
    jmethodID loadClass = env->GetMethodID(clClass, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
    
    jstring jName = env->NewStringUTF(dottedName.c_str());
    jclass result = (jclass)env->CallObjectMethod(classLoader, loadClass, jName);
    
    env->DeleteLocalRef(jName);
    env->DeleteLocalRef(classLoader);
    
    if (env->ExceptionCheck()) { env->ExceptionClear(); return nullptr; }
    return result;
}

// ---- Initialize all mappings and cache all field/method IDs upfront ----
bool SDK::Initialize(JNIEnv* env) {
    jclass localMc = env->FindClass("ave");
    
    if (!env->ExceptionCheck() && localMc != nullptr) {
        isLunar = false;
        map = {
            "ave", "A", "()Lave;", "f", "Lbdb;", "h", "Lbew;", "T", "Lavl;",
            "bdb", "j", "Ljava/util/List;",
            "pk", "s", "t", "u", "p", "q", "r", "y", "z", "aK", "()Ljava/util/UUID;",
            "wn",
            "avl", "c",
            "auz", "b", "c",
            "av", "()Z"
        };
        // Hand-filled missing combat mappings for Vanilla
        map.clickMouse = "ax"; map.rightClickMouse = "ay";
        map.playerController = "c"; map.PlayerController = "bda";
        map.getBlockReachDistance = "d"; map.jump = "bw"; map.hurtTime = "au";
        printf("[+] Detected Vanilla 1.8.9 (Notch Mappings)\n");
    } else {
        env->ExceptionClear();
        localMc = env->FindClass("net/minecraft/client/Minecraft");
        if (env->ExceptionCheck() || !localMc) {
            env->ExceptionClear();
            JavaVM* jvm; env->GetJavaVM(&jvm);
            jvmtiEnv* jvmti = nullptr;
            if (jvm->GetEnv((void**)&jvmti, JVMTI_VERSION_1_2) == JNI_OK) {
                jint classCount = 0; jclass* classes = nullptr;
                if (jvmti->GetLoadedClasses(&classCount, &classes) == JVMTI_ERROR_NONE) {
                    for (int i = 0; i < classCount; i++) {
                        char* sig = nullptr;
                        jvmti->GetClassSignature(classes[i], &sig, nullptr);
                        if (sig) {
                            if (strstr(sig, "Lnet/minecraft/client/Minecraft;")) {
                                if (!localMc) { localMc = (jclass)env->NewLocalRef(classes[i]); isLunar = true; }
                            } else if (strcmp(sig, "Lave;") == 0) {
                                if (!localMc) { localMc = (jclass)env->NewLocalRef(classes[i]); isLunar = false; }
                            }
                            jvmti->Deallocate((unsigned char*)sig);
                        }
                    }
                    jvmti->Deallocate((unsigned char*)classes);
                }
            }
            if (!localMc) return false;
        }
        
        if (isLunar) {
            map.Minecraft = "net/minecraft/client/Minecraft";
            map.getMinecraft = "getMinecraft";
            map.getMinecraftSig = "()Lnet/minecraft/client/Minecraft;";
            map.theWorld = "theWorld";
            map.theWorldSig = "Lnet/minecraft/client/multiplayer/WorldClient;";
            map.thePlayer = "thePlayer";
            map.thePlayerSig = "Lnet/minecraft/client/entity/EntityPlayerSP;";
            map.timer = "timer";
            map.timerSig = "Lnet/minecraft/util/Timer;";
            map.World = "net/minecraft/world/World";
            map.loadedEntityList = "loadedEntityList";
            map.loadedEntityListSig = "Ljava/util/List;";
            map.Entity = "net/minecraft/entity/Entity";
            map.posX = "posX"; map.posY = "posY"; map.posZ = "posZ";
            map.prevPosX = "prevPosX"; map.prevPosY = "prevPosY"; map.prevPosZ = "prevPosZ";
            map.rotationYaw = "rotationYaw"; map.rotationPitch = "rotationPitch";
            map.getUniqueID = "getUniqueID"; map.getUniqueIDSig = "()Ljava/util/UUID;";
            map.getName = "getName"; map.getNameSig = "()Ljava/lang/String;";
            map.getEntityId = "getEntityId"; map.getEntityIdSig = "()I";
            map.EntityPlayer = "net/minecraft/entity/player/EntityPlayer";
            map.Timer = "net/minecraft/util/Timer";
            map.renderPartialTicks = "renderPartialTicks";
            map.ActiveRenderInfo = "net/minecraft/client/renderer/ActiveRenderInfo";
            map.MODELVIEW = "MODELVIEW"; map.PROJECTION = "PROJECTION";
            map.getRenderItem = "getRenderItem";
            map.getRenderItemSig = "()Lnet/minecraft/client/renderer/entity/RenderItem;";
            map.RenderItem = "net/minecraft/client/renderer/entity/RenderItem";
            map.renderItemIntoGUI = "renderItemIntoGUI";
            map.renderItemIntoGUISig = "(Lnet/minecraft/item/ItemStack;II)V";
            map.getEquipmentInSlot = "getEquipmentInSlot";
            map.getEquipmentInSlotSig = "(I)Lnet/minecraft/item/ItemStack;";
            map.isSneaking = "isSneaking";
            map.isSneakingSig = "()Z";
            
            map.clickMouse = "clickMouse";
            map.rightClickMouse = "rightClickMouse";
            map.playerController = "playerController";
            map.PlayerController = "net/minecraft/client/multiplayer/PlayerControllerMP";
            map.getBlockReachDistance = "getBlockReachDistance";
            map.jump = "jump";
            map.rotationYaw = "rotationYaw";
            map.rotationPitch = "rotationPitch";
            map.hurtTime = "hurtTime";
            printf("[+] Detected Lunar Client 1.8.9 (MCP Mappings)\n");
        } else {
            map.Minecraft = "ave";
            map.getMinecraft = "A";
            map.getMinecraftSig = "()Lave;";
            map.theWorld = "f";
            map.theWorldSig = "Lbdb;";
            map.thePlayer = "h";
            map.thePlayerSig = "Lbew;";
            map.timer = "T";
            map.timerSig = "Lavl;";
            map.World = "bdb";
            map.loadedEntityList = "j";
            map.loadedEntityListSig = "Ljava/util/List;";
            map.Entity = "pk";
            map.posX = "s"; map.posY = "t"; map.posZ = "u";
            map.prevPosX = "p"; map.prevPosY = "q"; map.prevPosZ = "r";
            map.rotationYaw = "y"; map.rotationPitch = "z";
            map.getUniqueID = "aK"; map.getUniqueIDSig = "()Ljava/util/UUID;";
            map.getName = "e_"; map.getNameSig = "()Ljava/lang/String;";
            map.getEntityId = "F"; map.getEntityIdSig = "()I";
            map.EntityPlayer = "wn";
            map.Timer = "avl";
            map.renderPartialTicks = "c";
            map.ActiveRenderInfo = "auz";
            map.MODELVIEW = "b"; map.PROJECTION = "c";
            map.getRenderItem = "Z";
            map.getRenderItemSig = "()Lbjh;";
            map.RenderItem = "bjh";
            map.renderItemIntoGUI = "a";
            map.renderItemIntoGUISig = "(Lzx;II)V";
            map.getEquipmentInSlot = "p";
            map.getEquipmentInSlotSig = "(I)Lzx;";
            map.isSneaking = "av";
            map.isSneakingSig = "()Z";
            
            map.clickMouse = "ax";
            map.rightClickMouse = "ay";
            map.playerController = "c";
            map.PlayerController = "bda";
            map.getBlockReachDistance = "d";
            map.jump = "bw";
            map.rotationYaw = "y";
            map.rotationPitch = "z";
            map.hurtTime = "au";
            printf("[+] Detected Vanilla 1.8.9 (Notch Mappings)\n");
        }
    }
    
    // ---- Cache all Minecraft class/field/method IDs (done ONCE) ----
    mcClass = (jclass)env->NewGlobalRef(localMc);
    getMcMethod = env->GetStaticMethodID(mcClass, map.getMinecraft, map.getMinecraftSig);
    worldField = env->GetFieldID(mcClass, map.theWorld, map.theWorldSig);
    playerField = env->GetFieldID(mcClass, map.thePlayer, map.thePlayerSig);
    timerField = env->GetFieldID(mcClass, map.timer, map.timerSig);
    if (env->ExceptionCheck()) env->ExceptionClear();
    
    // World
    jclass worldClass = FindClassDynamic(env, map.World);
    if (worldClass) entitiesField = env->GetFieldID(worldClass, map.loadedEntityList, map.loadedEntityListSig);
    
    // Player class (for instanceof checks)
    jclass pc = FindClassDynamic(env, map.EntityPlayer);
    if (pc) playerClass = (jclass)env->NewGlobalRef(pc);
    
    // Timer
    jclass tc = FindClassDynamic(env, map.Timer);
    if (tc) {
        timerClass = (jclass)env->NewGlobalRef(tc);
        partialTicksField = env->GetFieldID(timerClass, map.renderPartialTicks, "F");
    }

    // Entity fields — cached once, used thousands of times
    jclass entityClass = FindClassDynamic(env, map.Entity);
    if (entityClass) {
        posXF = env->GetFieldID(entityClass, map.posX, "D");
        posYF = env->GetFieldID(entityClass, map.posY, "D");
        posZF = env->GetFieldID(entityClass, map.posZ, "D");
        prevXF = env->GetFieldID(entityClass, map.prevPosX, "D");
        prevYF = env->GetFieldID(entityClass, map.prevPosY, "D");
        prevZF = env->GetFieldID(entityClass, map.prevPosZ, "D");
        yawF = env->GetFieldID(entityClass, map.rotationYaw, "F");
        pitchF = env->GetFieldID(entityClass, map.rotationPitch, "F");
        getUuidMethod = env->GetMethodID(entityClass, map.getUniqueID, map.getUniqueIDSig);
        getNameMethod = env->GetMethodID(entityClass, map.getName, map.getNameSig);
        getEntityIdMethod = env->GetMethodID(entityClass, map.getEntityId, map.getEntityIdSig);
        isSneakingMethod = env->GetMethodID(entityClass, map.isSneaking, map.isSneakingSig);
        printf("[+] Entity fields cached OK\n");
    }
    jclass listClass = env->FindClass("java/util/List");
    if (listClass) {
        listSizeMethod = env->GetMethodID(listClass, "size", "()I");
        listGetMethod = env->GetMethodID(listClass, "get", "(I)Ljava/lang/Object;");
    }

    // UUID
    jclass uuidClass = env->FindClass("java/util/UUID");
    if (uuidClass) uuidVersionMethod = env->GetMethodID(uuidClass, "version", "()I");

    // Item Rendering
    getRenderItemMethod = env->GetMethodID(mcClass, map.getRenderItem, map.getRenderItemSig);
    if (env->ExceptionCheck()) { env->ExceptionClear(); printf("[!] getRenderItem not found\n"); }
    
    jclass localRenderItemClass = FindClassDynamic(env, map.RenderItem);
    if (localRenderItemClass) {
        renderItemClass = (jclass)env->NewGlobalRef(localRenderItemClass);
        renderItemIntoGUIMethod = env->GetMethodID(renderItemClass, map.renderItemIntoGUI, map.renderItemIntoGUISig);
        if (env->ExceptionCheck()) { env->ExceptionClear(); printf("[!] renderItemIntoGUI not found\n"); }
    }
    
    // We already have playerClass which inherits from EntityLivingBase
    // So we can look up getEquipmentInSlot directly on playerClass.
    if (playerClass) {
        getEquipmentInSlotMethod = env->GetMethodID(playerClass, map.getEquipmentInSlot, map.getEquipmentInSlotSig);
        if (env->ExceptionCheck()) { env->ExceptionClear(); printf("[!] getEquipmentInSlot not found\n"); }
    }
    
    // Combat
    clickMouseMethod = env->GetMethodID(mcClass, map.clickMouse, "()V");
    rightClickMouseMethod = env->GetMethodID(mcClass, map.rightClickMouse, "()V");
    playerControllerField = env->GetFieldID(mcClass, map.playerController, ("L" + std::string(map.PlayerController) + ";").c_str());
    
    jclass localPcCls = FindClassDynamic(env, map.PlayerController);
    if (localPcCls) {
        playerControllerClass = (jclass)env->NewGlobalRef(localPcCls);
        getBlockReachDistanceMethod = env->GetMethodID(playerControllerClass, map.getBlockReachDistance, "()F");
    }
    
    jumpMethod = env->GetMethodID(playerClass, map.jump, "()V");
    rotationYawField = env->GetFieldID(playerClass, map.rotationYaw, "F");
    rotationPitchField = env->GetFieldID(playerClass, map.rotationPitch, "F");
    hurtTimeField = env->GetFieldID(playerClass, map.hurtTime, "I"); // Using playerClass for hurtTime

    // ActiveRenderInfo — matrices + render position
    jclass localAri = FindClassDynamic(env, map.ActiveRenderInfo);
    if (localAri) {
        ariClass = (jclass)env->NewGlobalRef(localAri);
        mvField = env->GetStaticFieldID(ariClass, map.MODELVIEW, "Ljava/nio/FloatBuffer;");
        if (env->ExceptionCheck()) { env->ExceptionClear(); printf("[!] MODELVIEW field not found\n"); }
        projField = env->GetStaticFieldID(ariClass, map.PROJECTION, "Ljava/nio/FloatBuffer;");
        if (env->ExceptionCheck()) { env->ExceptionClear(); printf("[!] PROJECTION field not found\n"); }
        
        jfieldID posField = env->GetStaticFieldID(ariClass, "position", "Lnet/minecraft/util/Vec3;");
        if (env->ExceptionCheck()) { env->ExceptionClear(); posField = nullptr; }
        
        if (posField) {
            rpxField = (jfieldID)(intptr_t)1;
            rpyField = posField;
            jclass vec3Class = FindClassDynamic(env, "net/minecraft/util/Vec3");
            if (vec3Class) {
                rpzField = env->GetFieldID(vec3Class, "xCoord", "D");
            }
        } else {
            const char* rpxCandidates[] = {"renderPosX", "field_74588_d", "d", "f", nullptr};
            const char* rpyCandidates[] = {"renderPosY", "field_74586_e", "e", "g", nullptr};
            const char* rpzCandidates[] = {"renderPosZ", "field_74587_f", "f", "h", nullptr};
            
            rpxField = nullptr; rpyField = nullptr; rpzField = nullptr;
            for (int c = 0; rpxCandidates[c] && !rpxField; c++) {
                rpxField = env->GetStaticFieldID(ariClass, rpxCandidates[c], "D");
                if (env->ExceptionCheck()) { env->ExceptionClear(); rpxField = nullptr; }
            }
            for (int c = 0; rpyCandidates[c] && !rpyField; c++) {
                rpyField = env->GetStaticFieldID(ariClass, rpyCandidates[c], "D");
                if (env->ExceptionCheck()) { env->ExceptionClear(); rpyField = nullptr; }
            }
            for (int c = 0; rpzCandidates[c] && !rpzField; c++) {
                rpzField = env->GetStaticFieldID(ariClass, rpzCandidates[c], "D");
                if (env->ExceptionCheck()) { env->ExceptionClear(); rpzField = nullptr; }
            }
        }
        
        jclass fbClass = env->FindClass("java/nio/FloatBuffer");
        if (fbClass) floatGetMethod = env->GetMethodID(fbClass, "get", "(I)F");
    }

    if (env->ExceptionCheck()) env->ExceptionClear();
    printf("[+] SDK Ready\n");
    return true;
}

// ---- Simple accessors (no redundant lookups) ----
jobject SDK::GetMinecraft(JNIEnv* env) { return env->CallStaticObjectMethod(mcClass, getMcMethod); }
jobject SDK::GetWorld(JNIEnv* env, jobject mc) { return env->GetObjectField(mc, worldField); }
jobject SDK::GetPlayer(JNIEnv* env, jobject mc) { return env->GetObjectField(mc, playerField); }

// ---- Entity list (uses cached method IDs) ----
std::vector<jobject> SDK::GetPlayers(JNIEnv* env, jobject world) {
    std::vector<jobject> players;
    jobject list = env->GetObjectField(world, entitiesField);
    if (!list) return players;

    int size = env->CallIntMethod(list, listSizeMethod);
    for (int i = 0; i < size; i++) {
        jobject entity = env->CallObjectMethod(list, listGetMethod, i);
        if (entity) {
            if (env->IsInstanceOf(entity, playerClass)) players.push_back(entity);
            else env->DeleteLocalRef(entity);
        }
    }
    env->DeleteLocalRef(list);
    return players;
}

Vec3 SDK::GetEntityPos(JNIEnv* env, jobject entity) {
    return { (float)env->GetDoubleField(entity, posXF),
             (float)env->GetDoubleField(entity, posYF),
             (float)env->GetDoubleField(entity, posZF) };
}

Vec3 SDK::GetEntityPrevPos(JNIEnv* env, jobject entity) {
    return { (float)env->GetDoubleField(entity, prevXF),
             (float)env->GetDoubleField(entity, prevYF),
             (float)env->GetDoubleField(entity, prevZF) };
}

std::string SDK::GetEntityName(JNIEnv* env, jobject entity) {
    if (!entity || !getNameMethod) return "";
    jstring name = (jstring)env->CallObjectMethod(entity, getNameMethod);
    if (!name) return "";
    const char* str = env->GetStringUTFChars(name, nullptr);
    std::string ret(str);
    env->ReleaseStringUTFChars(name, str);
    env->DeleteLocalRef(name);
    return ret;
}

Rotation SDK::GetEntityRot(JNIEnv* env, jobject entity) {
    if (!entity || !yawF || !pitchF) return { 0, 0 };
    return { env->GetFloatField(entity, yawF), env->GetFloatField(entity, pitchF) };
}

int SDK::GetEntityId(JNIEnv* env, jobject entity) {
    if (!entity || !getEntityIdMethod) return -1;
    return env->CallIntMethod(entity, getEntityIdMethod);
}

float SDK::GetPartialTicks(JNIEnv* env, jobject mc) {
    if (!timerField || !partialTicksField) return 1.0f;
    jobject timer = env->GetObjectField(mc, timerField);
    if (!timer) return 1.0f;
    float pt = env->GetFloatField(timer, partialTicksField);
    env->DeleteLocalRef(timer);
    return pt;
}

int SDK::GetUUIDVersion(JNIEnv* env, jobject entity) {
    if (!getUuidMethod || !uuidVersionMethod) return 0;
    jobject uuid = env->CallObjectMethod(entity, getUuidMethod);
    if (!uuid) return 0;
    int ver = env->CallIntMethod(uuid, uuidVersionMethod);
    env->DeleteLocalRef(uuid);
    return ver;
}

bool SDK::IsPlayer(JNIEnv* env, jobject entity) {
    if (!playerClass) return false;
    return env->IsInstanceOf(entity, playerClass);
}

bool SDK::IsSneaking(JNIEnv* env, jobject entity) {
    if (!entity || !isSneakingMethod) return false;
    return env->CallBooleanMethod(entity, isSneakingMethod);
}

bool SDK::GetMatrices(JNIEnv* env, float* mvp, Vec3* renderPos) {
    if (!ariClass || !mvField || !projField || !floatGetMethod) return false;
    
    jobject mvBuf = env->GetStaticObjectField(ariClass, mvField);
    jobject projBuf = env->GetStaticObjectField(ariClass, projField);
    if (!mvBuf || !projBuf) {
        if (mvBuf) env->DeleteLocalRef(mvBuf);
        if (projBuf) env->DeleteLocalRef(projBuf);
        return false;
    }

    float mv[16], proj[16];
    for (int i = 0; i < 16; i++) {
        mv[i] = env->CallFloatMethod(mvBuf, floatGetMethod, i);
        proj[i] = env->CallFloatMethod(projBuf, floatGetMethod, i);
    }
    env->DeleteLocalRef(mvBuf);
    env->DeleteLocalRef(projBuf);
    
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            mvp[j * 4 + i] = proj[0 * 4 + i] * mv[j * 4 + 0] +
                              proj[1 * 4 + i] * mv[j * 4 + 1] +
                              proj[2 * 4 + i] * mv[j * 4 + 2] +
                              proj[3 * 4 + i] * mv[j * 4 + 3];
        }
    }
    
    if (rpxField && renderPos) {
        if ((intptr_t)rpxField == 1) {
            jobject posVec = env->GetStaticObjectField(ariClass, rpyField);
            if (posVec) {
                jclass vc = env->GetObjectClass(posVec);
                jfieldID xF = env->GetFieldID(vc, "xCoord", "D");
                jfieldID yF = env->GetFieldID(vc, "yCoord", "D");
                jfieldID zF = env->GetFieldID(vc, "zCoord", "D");
                if (!env->ExceptionCheck()) {
                    renderPos->x = (float)env->GetDoubleField(posVec, xF);
                    renderPos->y = (float)env->GetDoubleField(posVec, yF);
                    renderPos->z = (float)env->GetDoubleField(posVec, zF);
                } else env->ExceptionClear();
                env->DeleteLocalRef(posVec);
            }
        } else {
            renderPos->x = (float)env->GetStaticDoubleField(ariClass, rpxField);
            renderPos->y = (float)env->GetStaticDoubleField(ariClass, rpyField);
            renderPos->z = (float)env->GetStaticDoubleField(ariClass, rpzField);
        }
    }
    return true;
}

jobject SDK::GetRenderItem(JNIEnv* env, jobject mc) {
    if (!mc || !getRenderItemMethod) return nullptr;
    return env->CallObjectMethod(mc, getRenderItemMethod);
}

jobject SDK::GetEquipmentInSlot(JNIEnv* env, jobject player, int slot) {
    if (!player || !getEquipmentInSlotMethod) return nullptr;
    return env->CallObjectMethod(player, getEquipmentInSlotMethod, slot);
}

void SDK::RenderItemIntoGUI(JNIEnv* env, jobject renderItem, jobject itemStack, int x, int y) {
    if (!renderItem || !itemStack || !renderItemIntoGUIMethod) return;
    env->CallVoidMethod(renderItem, renderItemIntoGUIMethod, itemStack, x, y);
}

void SDK::ClickMouse(JNIEnv* env, jobject mc) {
    if (mc && clickMouseMethod) env->CallVoidMethod(mc, clickMouseMethod);
}

void SDK::RightClickMouse(JNIEnv* env, jobject mc) {
    if (mc && rightClickMouseMethod) env->CallVoidMethod(mc, rightClickMouseMethod);
}

void SDK::Jump(JNIEnv* env, jobject player) {
    if (player && jumpMethod) env->CallVoidMethod(player, jumpMethod);
}

void SDK::SetRotation(JNIEnv* env, jobject entity, float yaw, float pitch) {
    if (entity && rotationYawField && rotationPitchField) {
        env->SetFloatField(entity, rotationYawField, yaw);
        env->SetFloatField(entity, rotationPitchField, pitch);
    }
}

int SDK::GetHurtTime(JNIEnv* env, jobject entity) {
    if (entity && hurtTimeField) return env->GetIntField(entity, hurtTimeField);
    return 0;
}

float SDK::GetReachDistance(JNIEnv* env, jobject mc) {
    if (!mc || !playerControllerField || !getBlockReachDistanceMethod) return 3.0f;
    jobject pc = env->GetObjectField(mc, playerControllerField);
    if (!pc) return 3.0f;
    float dist = env->CallFloatMethod(pc, getBlockReachDistanceMethod);
    env->DeleteLocalRef(pc);
    return dist;
}
