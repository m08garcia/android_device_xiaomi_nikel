#define LOG_TAG "android.hardware.gatekeeper@1.0-service.nikel"

#include "Gatekeeper.h"

#include <dlfcn.h>
#include <unistd.h>
#include <log/log.h>

namespace android::hardware::gatekeeper::V1_0::implementation {

static constexpr const char* kGatekeeperHalPath = "/vendor/lib64/hw/gatekeeper.mt6797.so";
static constexpr const char* kGatekeeperWorkDir = "/data/misc/gatekeeper";

void Gatekeeper::ensureWorkDir() {
    if (chdir(kGatekeeperWorkDir) != 0) {
        ALOGW("chdir(%s) failed: %s", kGatekeeperWorkDir, strerror(errno));
    }
}

Gatekeeper::Gatekeeper() {
    ensureWorkDir();
    mLibHandle = dlopen(kGatekeeperHalPath, RTLD_NOW);
    if (!mLibHandle) {
        LOG_ALWAYS_FATAL("dlopen(%s) failed: %s", kGatekeeperHalPath, dlerror());
    }
    module = reinterpret_cast<const hw_module_t*>(dlsym(mLibHandle, HAL_MODULE_INFO_SYM_AS_STR));
    if (!module) {
        LOG_ALWAYS_FATAL("Missing HMI symbol in %s", kGatekeeperHalPath);
    }
    int ret = gatekeeper_open(module, &device);
    if (ret < 0 || !device) {
        LOG_ALWAYS_FATAL("Unable to open GateKeeper HAL (%d)", ret);
    }
    ALOGI("Opened Xiaomi Trustonic TEE Gatekeeper HAL (%s)", module->name);
}

Gatekeeper::~Gatekeeper() {
    if (device != nullptr) {
        int ret = gatekeeper_close(device);
        if (ret < 0) {
            ALOGE("Unable to close GateKeeper HAL (%d)", ret);
        }
    }
    if (mLibHandle != nullptr) {
        dlclose(mLibHandle);
    }
}

Return<void> Gatekeeper::enroll(uint32_t uid,
                                const hidl_vec<uint8_t>& currentPasswordHandle,
                                const hidl_vec<uint8_t>& currentPassword,
                                const hidl_vec<uint8_t>& desiredPassword,
                                enroll_cb cb) {
    ensureWorkDir();
    GatekeeperResponse rsp;
    uint8_t* enrolled_password_handle = nullptr;
    uint32_t enrolled_password_handle_length = 0;

    int ret = device->enroll(device, uid,
            currentPasswordHandle.size() ? currentPasswordHandle.data() : nullptr,
            currentPasswordHandle.size(),
            currentPassword.size() ? currentPassword.data() : nullptr,
            currentPassword.size(),
            desiredPassword.size() ? desiredPassword.data() : nullptr,
            desiredPassword.size(),
            &enrolled_password_handle, &enrolled_password_handle_length);
    if (!ret) {
        rsp.data.setToExternal(enrolled_password_handle,
                               enrolled_password_handle_length,
                               true);
        rsp.code = GatekeeperStatusCode::STATUS_OK;
    } else if (ret > 0) {
        rsp.timeout = ret;
        rsp.code = GatekeeperStatusCode::ERROR_RETRY_TIMEOUT;
    } else {
        rsp.code = GatekeeperStatusCode::ERROR_GENERAL_FAILURE;
    }
    cb(rsp);
    return Void();
}

Return<void> Gatekeeper::verify(uint32_t uid,
                                uint64_t challenge,
                                const hidl_vec<uint8_t>& enrolledPasswordHandle,
                                const hidl_vec<uint8_t>& providedPassword,
                                verify_cb cb) {
    ensureWorkDir();
    GatekeeperResponse rsp;
    uint8_t* auth_token = nullptr;
    uint32_t auth_token_length = 0;
    bool request_reenroll = false;

    int ret = device->verify(device, uid, challenge,
            enrolledPasswordHandle.size() ? enrolledPasswordHandle.data() : nullptr,
            enrolledPasswordHandle.size(),
            providedPassword.size() ? providedPassword.data() : nullptr,
            providedPassword.size(),
            &auth_token, &auth_token_length,
            &request_reenroll);
    if (!ret) {
        rsp.data.setToExternal(auth_token, auth_token_length, true);
        rsp.code = request_reenroll ? GatekeeperStatusCode::STATUS_REENROLL
                                    : GatekeeperStatusCode::STATUS_OK;
    } else if (ret > 0) {
        rsp.timeout = ret;
        rsp.code = GatekeeperStatusCode::ERROR_RETRY_TIMEOUT;
    } else {
        rsp.code = GatekeeperStatusCode::ERROR_GENERAL_FAILURE;
    }
    cb(rsp);
    return Void();
}

Return<void> Gatekeeper::deleteUser(uint32_t uid, deleteUser_cb cb) {
    ensureWorkDir();
    GatekeeperResponse rsp;
    if (device->delete_user != nullptr) {
        int ret = device->delete_user(device, uid);
        if (!ret) {
            rsp.code = GatekeeperStatusCode::STATUS_OK;
        } else if (ret > 0) {
            rsp.timeout = ret;
            rsp.code = GatekeeperStatusCode::ERROR_RETRY_TIMEOUT;
        } else {
            rsp.code = GatekeeperStatusCode::ERROR_GENERAL_FAILURE;
        }
    } else {
        rsp.code = GatekeeperStatusCode::ERROR_NOT_IMPLEMENTED;
    }
    cb(rsp);
    return Void();
}

Return<void> Gatekeeper::deleteAllUsers(deleteAllUsers_cb cb) {
    ensureWorkDir();
    GatekeeperResponse rsp;
    if (device->delete_all_users != nullptr) {
        int ret = device->delete_all_users(device);
        if (!ret) {
            rsp.code = GatekeeperStatusCode::STATUS_OK;
        } else if (ret > 0) {
            rsp.timeout = ret;
            rsp.code = GatekeeperStatusCode::ERROR_RETRY_TIMEOUT;
        } else {
            rsp.code = GatekeeperStatusCode::ERROR_GENERAL_FAILURE;
        }
    } else {
        rsp.code = GatekeeperStatusCode::ERROR_NOT_IMPLEMENTED;
    }
    cb(rsp);
    return Void();
}

}  // namespace android::hardware::gatekeeper::V1_0::implementation
