// libnikelshim: Android 6.0 (nikel) audio + camera HAL compatibility shims for Android 13.
#include <android/log.h>
#include <dlfcn.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <string>

extern "C" {

// ---- MediaTek Android 6 xlog ----
int __xlog_buf_printf(int /*bufid*/, const void* /*rec*/, const char* /*tag*/, ...) {
    return 0;
}

// ---- Audio HAL (nikel Marshmallow audio.primary.mt6797.so) VoiceUnlock stubs ----
int _ZN7android11AudioSystem24getVoiceUnlockDLInstanceEv() { return 0; }
int _ZN7android11AudioSystem23GetVoiceUnlockDLLatencyEv() { return 0; }
int _ZN7android11AudioSystem17SetVoiceUnlockSRCEjj(uint32_t, uint32_t) { return 0; }
bool _ZN7android11AudioSystem18startVoiceUnlockDLEv() { return false; }
bool _ZN7android11AudioSystem25freeVoiceUnlockDLInstanceEv() { return true; }
bool _ZN7android11AudioSystem17stopVoiceUnlockDLEv() { return true; }
int _ZN7android11AudioSystem15ReadRefFromRingEPvjS1_(void*, uint32_t, void*) { return 0; }
int _ZN7android11AudioSystem20GetVoiceUnlockULTimeEPv(void*) { return 0; }

// ---- ICU 55 stubs for nikel libaudio_param_parser.so ----
void UCNV_FROM_U_CALLBACK_STOP_55(const void*, void*, const uint16_t*, int32_t, int32_t, int, int*) {}
void UCNV_TO_U_CALLBACK_STOP_55(const void*, void*, const char*, int32_t, int, int*) {}
void* ucnv_open_55(const char* /*name*/, int* err) {
    if (err) *err = 4;
    return nullptr;
}
void ucnv_close_55(void*) {}
void ucnv_setFromUCallBack_55(void*, void*, const void*, void**, const void**, int* err) {
    if (err) *err = 0;
}
void ucnv_setToUCallBack_55(void*, void*, const void*, void**, const void**, int* err) {
    if (err) *err = 0;
}
void ucnv_convertEx_55(void*, void*, char**, const char*, const char**, const char*,
                       uint16_t*, uint16_t**, uint16_t**, const uint16_t*, int8_t, int8_t, int* err) {
    if (err) *err = 4;
}

// ---- Camera HAL (nikel Marshmallow) stubs ----
extern const char _ZN7android16CameraParameters21SNAPSHOT_PICTURE_FLIPE[] = "snapshot-picture-flip";
void _ZN7android16CameraParameters20setCameraPictureFlipEi(void* /*self*/, int /*flip*/) {}

char _ZN7android9SingletonIN5NSCam8PlatformEE5sLockE[64] = {0};
void* _ZN7android9SingletonIN5NSCam8PlatformEE9sInstanceE = nullptr;
void* _ZN5NSCam8Platform7getPerfEv(void* /*self*/) { return nullptr; }

// ---- Android M SensorManager(const String16&) -> dlsym(SensorManager()) ----
typedef void (*SensorMgrCtorFn)(void*);
void _ZN7android13SensorManagerC1ERKNS_8String16E(void* self, const void*) {
    static SensorMgrCtorFn fn = reinterpret_cast<SensorMgrCtorFn>(
            dlsym(RTLD_DEFAULT, "_ZN7android13SensorManagerC1Ev"));
    if (fn) fn(self);
}

// ---- IPermissionController::asInterface(const sp<IBinder>&) -> returns sp<IPermissionController>(nullptr) ----
// sp<T> is a non-trivial class (has dtor), returned via sret hidden pointer on ARM32.
struct NikelSpRet { void* ptr; ~NikelSpRet() {} };
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wreturn-type-c-linkage"
NikelSpRet _ZN7android21IPermissionController11asInterfaceERKNS_2spINS_7IBinderEEE(const void*) {
    return NikelSpRet{nullptr};
}
#pragma clang diagnostic pop

// ---- Android M 4-arg GraphicBuffer(w, h, format, usage) -> dlsym(A13 5-arg GraphicBuffer) ----
typedef void (*Gb5CtorFn)(void*, uint32_t, uint32_t, int, uint32_t, std::string);
void _ZN7android13GraphicBufferC1Ejjij(
        void* self, uint32_t w, uint32_t h, int format, uint32_t usage) {
    static Gb5CtorFn fn = reinterpret_cast<Gb5CtorFn>(dlsym(
            RTLD_DEFAULT,
            "_ZN7android13GraphicBufferC1EjjijNSt3__112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEE"));
    if (fn) fn(self, w, h, format, usage, std::string("nikel"));
}


// ---- Android M Thread::run(name=nullptr, ...) -> Android 13 aborts if name is null ----
typedef int (*ThreadRunFn)(void*, const char*, int, size_t);
int _ZN7android6Thread3runEPKcij(void* self, const char* name, int priority, size_t stack) {
    static ThreadRunFn real_run = reinterpret_cast<ThreadRunFn>(
            dlsym(RTLD_NEXT, "_ZN7android6Thread3runEPKcij"));
    if (!name || !name[0]) name = "MtkCamThread";
    return real_run ? real_run(self, name, priority, stack) : -1;
}


// ---- Unused NDK native_app_glue symbols referenced by stock libfvaudio_call.so ----
void* AConfiguration_new() { return nullptr; }
void AConfiguration_delete(void*) {}
void AConfiguration_fromAssetManager(void*, void*) {}
void AConfiguration_getCountry(void*, char* out) { if (out) { out[0] = 0; out[1] = 0; } }
void AConfiguration_getLanguage(void*, char* out) { if (out) { out[0] = 0; out[1] = 0; } }
void AInputQueue_attachLooper(void*, void*, int, void*, void*) {}
void AInputQueue_detachLooper(void*) {}
int32_t AInputQueue_getEvent(void*, void**) { return -1; }
int32_t AInputQueue_preDispatchEvent(void*, void*) { return 0; }
void AInputQueue_finishEvent(void*, void*, int) {}
void* ALooper_prepare(int) { return nullptr; }
int ALooper_addFd(void*, int, int, int, void*, void*) { return -1; }


// ---- Block mediacodec (libMtkOmxVdecEx.so) from calling GuiExtService ----
// Under SELinux Permissive, mediacodec can reach GuiExtService in composer@2.1-service,
// which segfaults composer (BufferQueueConsumer ABI mismatch) and restarts SurfaceFlinger.
// Returning NO_INIT (-19) matches m95 SELinux Enforcing denial and falls back cleanly to ION.
int _ZN7android20GuiExtClientProducer5allocEjjjPj(
        void* /*self*/, uint32_t /*w*/, uint32_t /*h*/, uint32_t /*fmt*/, uint32_t* /*id*/) {
    return -19; /* -ENODEV / NO_INIT */
}
int _ZN7android20GuiExtClientProducer4freeEj(void* /*self*/, uint32_t /*id*/) {
    return 0;
}


// ---- CPQRszFW Marshmallow (nikel libdpframework.so) <-> Nougat (m95 libpq_prot.so) adapter ----
// Marshmallow RszInput is 40B (uint16_t/uint8_t) and RszOutput is 76B;
// Nougat RszInput is 72B (all uint32_t, enable at +40) and RszOutput is 168B.
// Also Nougat CPQRszFW object is 168B vs Marshmallow 140B, so keep a safe Nougat instance.
static uint8_t g_rsz_fw_n[256] __attribute__((aligned(16)));
static bool g_rsz_fw_inited = false;

typedef void (*RszInitFn)(void*);
typedef void (*RszInitPlatFn)(void*, const void*, void*);
typedef void (*RszCalcFn)(void*, const void*, void*);

static void* get_pq_prot_handle() {
    static void* h = nullptr;
    if (!h) {
        h = dlopen("libpq_prot.so", RTLD_LAZY | RTLD_NOLOAD);
        if (!h) h = dlopen("/vendor/lib/libpq_prot.so", RTLD_LAZY);
    }
    return h;
}

static void ensure_rsz_fw_init() {
    if (!g_rsz_fw_inited) {
        void* h = get_pq_prot_handle();
        RszInitFn real_init = h ? reinterpret_cast<RszInitFn>(
                dlsym(h, "_ZN8CPQRszFW10initializeEv")) : nullptr;
        if (real_init) {
            real_init(g_rsz_fw_n);
            g_rsz_fw_inited = true;
        }
    }
}

void _ZN8CPQRszFW10initializeEv(void* /*self*/) {
    g_rsz_fw_inited = false;
    ensure_rsz_fw_init();
}

void _ZN8CPQRszFW14onInitPlatformERK12RszInitParamP10RszInitReg(
        void* /*self*/, const void* /*param*/, void* /*reg*/) {
    ensure_rsz_fw_init();
}

void _ZN8CPQRszFW11onCalculateEPK8RszInputP9RszOutput(
        void* /*self*/, const void* in_m_ptr, void* out_m_ptr) {
    ensure_rsz_fw_init();
    static RszCalcFn real_calc = nullptr;
    if (!real_calc) {
        void* h = get_pq_prot_handle();
        if (h) {
            real_calc = reinterpret_cast<RszCalcFn>(
                    dlsym(h, "_ZN8CPQRszFW11onCalculateEPK8RszInputP9RszOutput"));
        }
    }
    if (!real_calc || !in_m_ptr || !out_m_ptr) {
        __android_log_print(ANDROID_LOG_ERROR, "nikelshim",
                            "CPQRszFW::onCalculate missing real_calc=%p", real_calc);
        return;
    }

    const uint8_t* in_m = reinterpret_cast<const uint8_t*>(in_m_ptr);
    uint8_t* out_m = reinterpret_cast<uint8_t*>(out_m_ptr);

    uint32_t in_n[18] = {0};
    in_n[0]  = *reinterpret_cast<const uint16_t*>(in_m + 0);   // srcWidth
    in_n[1]  = *reinterpret_cast<const uint16_t*>(in_m + 2);   // srcHeight
    in_n[2]  = *reinterpret_cast<const uint16_t*>(in_m + 4);   // dstWidth
    in_n[3]  = *reinterpret_cast<const uint16_t*>(in_m + 6);   // dstHeight
    in_n[4]  = *reinterpret_cast<const uint16_t*>(in_m + 8);   // cropOffsetX
    in_n[5]  = *reinterpret_cast<const uint32_t*>(in_m + 12);  // cropSubpixX
    in_n[6]  = *reinterpret_cast<const uint16_t*>(in_m + 16);  // cropOffsetY
    in_n[7]  = *reinterpret_cast<const uint32_t*>(in_m + 20);  // cropSubpixY
    in_n[8]  = *reinterpret_cast<const uint16_t*>(in_m + 24);  // cropWidth
    in_n[9]  = *reinterpret_cast<const uint16_t*>(in_m + 26);  // cropHeight
    in_n[10] = in_m[28];                                       // enable
    if (in_n[8] == 0) in_n[8] = in_n[0];
    if (in_n[9] == 0) in_n[9] = in_n[1];
    if (in_n[10] == 0) in_n[10] = 1;

    uint32_t out_n[48] = {0};
    real_calc(g_rsz_fw_n, in_n, out_n);

    // Populate Marshmallow RszOutput (76B)
    out_m[0] = static_cast<uint8_t>(out_n[0]);   // rszEnable
    out_m[1] = static_cast<uint8_t>(out_n[1]);   // horiEnable
    out_m[2] = static_cast<uint8_t>(out_n[2]);   // vertEnable
    out_m[3] = static_cast<uint8_t>(out_n[3]);   // vertFirst
    out_m[4] = static_cast<uint8_t>(out_n[4]);   // horiAlgo
    out_m[5] = static_cast<uint8_t>(out_n[5]);   // vertAlgo
    out_m[6] = static_cast<uint8_t>(out_n[6]);   // horiTable
    out_m[7] = static_cast<uint8_t>(out_n[7]);   // vertTable
    *reinterpret_cast<uint32_t*>(out_m + 8)  = out_n[8];   // horiPrecision (sp+52 -> r4+268)
    *reinterpret_cast<uint32_t*>(out_m + 12) = out_n[9];   // vertPrecision (sp+56 -> r4+272)
    *reinterpret_cast<uint32_t*>(out_m + 16) = out_n[10];  // horiCoeffStep (sp+60 -> r4+260)
    *reinterpret_cast<uint32_t*>(out_m + 20) = out_n[11];  // vertCoeffStep (sp+64 -> r4+264)

    static int log_cnt = 0;
    if (log_cnt < 6) {
        log_cnt++;
        __android_log_print(ANDROID_LOG_INFO, "nikelshim",
                            "CPQRszFW %ux%u(crop %ux%u)->%ux%u algo=%u,%u prec=%u,%u step=%u,%u",
                            in_n[0], in_n[1], in_n[8], in_n[9], in_n[2], in_n[3],
                            out_n[4], out_n[5], out_n[8], out_n[9], out_n[10], out_n[11]);
    }
}

}  // extern "C"
