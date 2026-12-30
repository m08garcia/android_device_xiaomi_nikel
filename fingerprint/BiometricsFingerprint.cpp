/*
 * Copyright (C) 2017 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#define LOG_TAG "fingerprint@2.0-service.m95"
#define LOG_VERBOSE "android.hardware.biometrics.fingerprint@2.0-service"

#include <hardware/hw_auth_token.h>
#include <hardware/hardware.h>
#include <hardware/fingerprint.h>
#include "BiometricsFingerprint.h"

#include <dlfcn.h>
#include <inttypes.h>
#include <string.h>
#include <unistd.h>
#include <fstream>
#include <string>
#include <vector>

namespace android {
namespace hardware {
namespace biometrics {
namespace fingerprint {
namespace V2_1 {
namespace implementation {

using RequestStatus =
        android::hardware::biometrics::fingerprint::V2_1::RequestStatus;

BiometricsFingerprint *BiometricsFingerprint::sInstance = nullptr;

BiometricsFingerprint::BiometricsFingerprint() : mClientCallback(nullptr), mDevice(nullptr) {
    sInstance = this;
    mDevice = openHal();
    if (!mDevice) {
        ALOGI("Standard FPC HAL unavailable, probing Goodix libgf_hal.so...");
        if (openGoodixHal()) {
            ALOGI("Goodix libgf_hal.so initialized successfully!");
        } else {
            ALOGE("Can't open any fingerprint HAL module (FPC or Goodix)");
        }
    }
}

BiometricsFingerprint::~BiometricsFingerprint() {
    ALOGV("~BiometricsFingerprint()");
    if (mUseGoodix) {
        if (mGf.exit) {
            mGf.exit(&mGfDev);
        }
        if (mGf.handle) {
            dlclose(mGf.handle);
            mGf.handle = nullptr;
        }
        mUseGoodix = false;
        return;
    }
    if (mDevice == nullptr) {
        return;
    }
    int err;
    if (0 != (err = mDevice->common.close(
            reinterpret_cast<hw_device_t*>(mDevice)))) {
        ALOGE("Can't close fingerprint module, error: %d", err);
        return;
    }
    mDevice = nullptr;
}

uint64_t BiometricsFingerprint::getDeviceId() const {
    if (mUseGoodix) {
        return reinterpret_cast<uint64_t>(&mGfDev);
    }
    return reinterpret_cast<uint64_t>(mDevice);
}

bool BiometricsFingerprint::openGoodixHal() {
    void* h = dlopen("/vendor/lib64/libgf_hal.so", RTLD_NOW);
    if (!h) {
        ALOGE("dlopen libgf_hal.so failed: %s", dlerror());
        return false;
    }
    mGf.handle = h;
    mGf.init = reinterpret_cast<decltype(mGf.init)>(dlsym(h, "gf_hal_init"));
    mGf.exit = reinterpret_cast<decltype(mGf.exit)>(dlsym(h, "gf_hal_exit"));
    mGf.pre_enroll = reinterpret_cast<decltype(mGf.pre_enroll)>(dlsym(h, "gf_hal_pre_enroll"));
    mGf.enroll = reinterpret_cast<decltype(mGf.enroll)>(dlsym(h, "gf_hal_enroll"));
    mGf.post_enroll = reinterpret_cast<decltype(mGf.post_enroll)>(dlsym(h, "gf_hal_post_enroll"));
    mGf.get_auth_id = reinterpret_cast<decltype(mGf.get_auth_id)>(dlsym(h, "gf_hal_get_auth_id"));
    mGf.cancel = reinterpret_cast<decltype(mGf.cancel)>(dlsym(h, "gf_hal_cancel"));
    mGf.enumerate = reinterpret_cast<decltype(mGf.enumerate)>(dlsym(h, "gf_hal_enumerate"));
    mGf.remove = reinterpret_cast<decltype(mGf.remove)>(dlsym(h, "gf_hal_remove"));
    mGf.set_active_group = reinterpret_cast<decltype(mGf.set_active_group)>(dlsym(h, "gf_hal_set_active_group"));
    mGf.authenticate = reinterpret_cast<decltype(mGf.authenticate)>(dlsym(h, "gf_hal_authenticate"));

    if (!mGf.init || !mGf.pre_enroll || !mGf.enroll || !mGf.post_enroll ||
        !mGf.get_auth_id || !mGf.cancel || !mGf.remove ||
        !mGf.set_active_group || !mGf.authenticate) {
        ALOGE("Missing required symbols in libgf_hal.so");
        dlclose(h);
        mGf = GfHalOps{};
        return false;
    }

    memset(&mGfDev, 0, sizeof(mGfDev));
    mGfDev.notify = BiometricsFingerprint::notify;

    int32_t rc = mGf.init(&mGfDev);
    if (rc != 0) {
        ALOGE("gf_hal_init failed: %d", rc);
        dlclose(h);
        mGf = GfHalOps{};
        return false;
    }
    mUseGoodix = true;
    return true;
}

Return<RequestStatus> BiometricsFingerprint::ErrorFilter(int32_t error) {
    switch(error) {
        case 0: return RequestStatus::SYS_OK;
        case -2: return RequestStatus::SYS_ENOENT;
        case -4: return RequestStatus::SYS_EINTR;
        case -5: return RequestStatus::SYS_EIO;
        case -11: return RequestStatus::SYS_EAGAIN;
        case -12: return RequestStatus::SYS_ENOMEM;
        case -13: return RequestStatus::SYS_EACCES;
        case -14: return RequestStatus::SYS_EFAULT;
        case -16: return RequestStatus::SYS_EBUSY;
        case -22: return RequestStatus::SYS_EINVAL;
        case -28: return RequestStatus::SYS_ENOSPC;
        case -110: return RequestStatus::SYS_ETIMEDOUT;
        default:
            ALOGE("An unknown error returned from fingerprint vendor library: %d", error);
            return RequestStatus::SYS_UNKNOWN;
    }
}

Return<RequestStatus> BiometricsFingerprint::GoodixErrorFilter(int32_t error) {
    if (error == 0) {
        return RequestStatus::SYS_OK;
    }
    ALOGE("Goodix HAL returned error: %d", error);
    return RequestStatus::SYS_EIO;
}

FingerprintError BiometricsFingerprint::VendorErrorFilter(int32_t error,
            int32_t* vendorCode) {
    *vendorCode = 0;
    switch(error) {
        case FINGERPRINT_ERROR_HW_UNAVAILABLE:
            return FingerprintError::ERROR_HW_UNAVAILABLE;
        case FINGERPRINT_ERROR_UNABLE_TO_PROCESS:
            return FingerprintError::ERROR_UNABLE_TO_PROCESS;
        case FINGERPRINT_ERROR_TIMEOUT:
            return FingerprintError::ERROR_TIMEOUT;
        case FINGERPRINT_ERROR_NO_SPACE:
            return FingerprintError::ERROR_NO_SPACE;
        case FINGERPRINT_ERROR_CANCELED:
            return FingerprintError::ERROR_CANCELED;
        case FINGERPRINT_ERROR_UNABLE_TO_REMOVE:
            return FingerprintError::ERROR_UNABLE_TO_REMOVE;
        case FINGERPRINT_ERROR_LOCKOUT:
            return FingerprintError::ERROR_LOCKOUT;
        default:
            if (error >= FINGERPRINT_ERROR_VENDOR_BASE) {
                *vendorCode = error - FINGERPRINT_ERROR_VENDOR_BASE;
                return FingerprintError::ERROR_VENDOR;
            }
    }
    ALOGE("Unknown error from fingerprint vendor library: %d", error);
    return FingerprintError::ERROR_UNABLE_TO_PROCESS;
}

FingerprintAcquiredInfo BiometricsFingerprint::VendorAcquiredFilter(
        int32_t info, int32_t* vendorCode) {
    *vendorCode = 0;
    switch(info) {
        case FINGERPRINT_ACQUIRED_GOOD:
            return FingerprintAcquiredInfo::ACQUIRED_GOOD;
        case FINGERPRINT_ACQUIRED_PARTIAL:
            return FingerprintAcquiredInfo::ACQUIRED_PARTIAL;
        case FINGERPRINT_ACQUIRED_INSUFFICIENT:
            return FingerprintAcquiredInfo::ACQUIRED_INSUFFICIENT;
        case FINGERPRINT_ACQUIRED_IMAGER_DIRTY:
            return FingerprintAcquiredInfo::ACQUIRED_IMAGER_DIRTY;
        case FINGERPRINT_ACQUIRED_TOO_SLOW:
            return FingerprintAcquiredInfo::ACQUIRED_TOO_SLOW;
        case FINGERPRINT_ACQUIRED_TOO_FAST:
            return FingerprintAcquiredInfo::ACQUIRED_TOO_FAST;
        default:
            if (info >= FINGERPRINT_ACQUIRED_VENDOR_BASE) {
                *vendorCode = info - FINGERPRINT_ACQUIRED_VENDOR_BASE;
                return FingerprintAcquiredInfo::ACQUIRED_VENDOR;
            }
    }
    ALOGE("Unknown acquiredmsg from fingerprint vendor library: %d", info);
    return FingerprintAcquiredInfo::ACQUIRED_INSUFFICIENT;
}

Return<uint64_t> BiometricsFingerprint::setNotify(
        const sp<IBiometricsFingerprintClientCallback>& clientCallback) {
    std::lock_guard<std::mutex> lock(mClientCallbackMutex);
    mClientCallback = clientCallback;
    return getDeviceId();
}

Return<uint64_t> BiometricsFingerprint::preEnroll()  {
    if (mUseGoodix) return mGf.pre_enroll(&mGfDev);
    return mDevice ? mDevice->pre_enroll(mDevice) : 0;
}

Return<RequestStatus> BiometricsFingerprint::enroll(const hidl_array<uint8_t, 69>& hat,
        uint32_t gid, uint32_t timeoutSec) {
    const hw_auth_token_t* authToken =
        reinterpret_cast<const hw_auth_token_t*>(hat.data());
    if (mUseGoodix) return GoodixErrorFilter(mGf.enroll(&mGfDev, authToken, gid, timeoutSec));
    if (!mDevice) return RequestStatus::SYS_UNKNOWN;
    return ErrorFilter(mDevice->enroll(mDevice, authToken, gid, timeoutSec));
}

Return<RequestStatus> BiometricsFingerprint::postEnroll() {
    if (mUseGoodix) return GoodixErrorFilter(mGf.post_enroll(&mGfDev));
    if (!mDevice) return RequestStatus::SYS_UNKNOWN;
    return ErrorFilter(mDevice->post_enroll(mDevice));
}

Return<uint64_t> BiometricsFingerprint::getAuthenticatorId() {
    if (mUseGoodix) return mGf.get_auth_id(&mGfDev);
    return mDevice ? mDevice->get_authenticator_id(mDevice) : 0;
}

Return<RequestStatus> BiometricsFingerprint::cancel() {
    if (mUseGoodix) return GoodixErrorFilter(mGf.cancel(&mGfDev));
    if (!mDevice) return RequestStatus::SYS_UNKNOWN;
    return ErrorFilter(mDevice->cancel(mDevice));
}

static const char* kLedgerName = "/nikel_templates.txt";

std::vector<uint32_t> BiometricsFingerprint::ledgerLoad() {
    std::vector<uint32_t> ids;
    if (mStorePath.empty()) return ids;
    std::ifstream in(mStorePath + kLedgerName);
    uint32_t id;
    while (in >> id) if (id != 0) ids.push_back(id);
    return ids;
}

void BiometricsFingerprint::ledgerSave(const std::vector<uint32_t>& ids) {
    if (mStorePath.empty()) return;
    std::ofstream out(mStorePath + kLedgerName, std::ios::trunc);
    for (uint32_t id : ids) out << id << "\n";
}

void BiometricsFingerprint::ledgerAdd(uint32_t fid) {
    std::lock_guard<std::mutex> lock(mLedgerMutex);
    std::vector<uint32_t> ids = ledgerLoad();
    for (uint32_t id : ids) if (id == fid) return;
    ids.push_back(fid);
    ledgerSave(ids);
}

void BiometricsFingerprint::ledgerRemove(uint32_t fid) {
    std::lock_guard<std::mutex> lock(mLedgerMutex);
    std::vector<uint32_t> ids = ledgerLoad();
    std::vector<uint32_t> keep;
    for (uint32_t id : ids) if (fid != 0 && id != fid) keep.push_back(id);
    ledgerSave(keep);
}

Return<RequestStatus> BiometricsFingerprint::enumerate()  {
    std::lock_guard<std::mutex> lock(mClientCallbackMutex);
    if (mClientCallback == nullptr) {
        ALOGE("enumerate(): no client callback registered");
        return RequestStatus::SYS_ENOENT;
    }
    const uint64_t devId = getDeviceId();

    if (mUseGoodix && mGf.enumerate) {
        fingerprint_finger_id_t results[5] = {};
        uint32_t count = 5;
        int32_t rc = mGf.enumerate(&mGfDev, results, &count);
        ALOGD("Goodix enumerate(): rc=%d count=%u", rc, count);
        if (rc == 0 && count > 0 && count <= 5) {
            for (uint32_t i = 0; i < count; i++) {
                if (!mClientCallback->onEnumerate(devId, results[i].fid,
                        results[i].gid, count - 1 - i).isOk()) {
                    ALOGE("failed to invoke fingerprint onEnumerate callback");
                }
            }
            return RequestStatus::SYS_OK;
        }
        if (!mClientCallback->onEnumerate(devId, 0, mGid, 0).isOk()) {
            ALOGE("failed to invoke fingerprint onEnumerate callback");
        }
        return RequestStatus::SYS_OK;
    }

    std::vector<uint32_t> ids;
    {
        std::lock_guard<std::mutex> l(mLedgerMutex);
        ids = ledgerLoad();
    }
    if (ids.empty()) {
        if (!mClientCallback->onEnumerate(devId, 0, mGid, 0).isOk())
            ALOGE("failed to invoke fingerprint onEnumerate callback");
        return RequestStatus::SYS_OK;
    }
    for (size_t i = 0; i < ids.size(); i++) {
        if (!mClientCallback->onEnumerate(devId, ids[i], mGid,
                static_cast<uint32_t>(ids.size() - 1 - i)).isOk())
            ALOGE("failed to invoke fingerprint onEnumerate callback");
    }
    return RequestStatus::SYS_OK;
}

Return<RequestStatus> BiometricsFingerprint::remove(uint32_t gid, uint32_t fid) {
    if (mUseGoodix) return GoodixErrorFilter(mGf.remove(&mGfDev, gid, fid));
    if (!mDevice) return RequestStatus::SYS_UNKNOWN;
    return ErrorFilter(mDevice->remove(mDevice, gid, fid));
}

Return<RequestStatus> BiometricsFingerprint::setActiveGroup(uint32_t gid,
        const hidl_string& storePath) {
    if (storePath.size() >= PATH_MAX || storePath.size() <= 0) {
        ALOGE("Bad path length: %zd", storePath.size());
        return RequestStatus::SYS_EINVAL;
    }
    if (access(storePath.c_str(), W_OK)) {
        return RequestStatus::SYS_EINVAL;
    }
    {
        std::lock_guard<std::mutex> lock(mLedgerMutex);
        mStorePath = storePath.c_str();
        mGid = gid;
    }
    if (mUseGoodix) return GoodixErrorFilter(mGf.set_active_group(&mGfDev, gid));
    if (!mDevice) return RequestStatus::SYS_UNKNOWN;
    return ErrorFilter(mDevice->set_active_group(mDevice, gid, storePath.c_str()));
}

Return<RequestStatus> BiometricsFingerprint::authenticate(uint64_t operationId,
        uint32_t gid) {
    if (mUseGoodix) return GoodixErrorFilter(mGf.authenticate(&mGfDev, operationId, gid));
    if (!mDevice) return RequestStatus::SYS_UNKNOWN;
    return ErrorFilter(mDevice->authenticate(mDevice, operationId, gid));
}

IBiometricsFingerprint* BiometricsFingerprint::getInstance() {
    if (!sInstance) {
        sInstance = new BiometricsFingerprint();
    }
    return sInstance;
}

fingerprint_device_t* BiometricsFingerprint::openHal() {
    int err;
    const hw_module_t *hw_mdl = nullptr;
    ALOGD("Opening fingerprint hal library...");
    if (0 != (err = hw_get_module(FINGERPRINT_HARDWARE_MODULE_ID, &hw_mdl))) {
        ALOGE("Can't open fingerprint HW Module, error: %d", err);
        return nullptr;
    }
    if (hw_mdl == nullptr) {
        ALOGE("No valid fingerprint module");
        return nullptr;
    }
    fingerprint_module_t const *module =
        reinterpret_cast<const fingerprint_module_t*>(hw_mdl);
    if (module->common.methods->open == nullptr) {
        ALOGE("No valid open method");
        return nullptr;
    }
    hw_device_t *device = nullptr;
    if (0 != (err = module->common.methods->open(hw_mdl, nullptr, &device))) {
        ALOGE("Can't open fingerprint methods, error: %d", err);
        return nullptr;
    }
    if (device->version != HARDWARE_MODULE_API_VERSION(2, 0) &&
        device->version != HARDWARE_MODULE_API_VERSION(2, 1)) {
        ALOGE("Wrong fp version. Got %d", device->version);
        return nullptr;
    }
    fingerprint_device_t* fp_device =
        reinterpret_cast<fingerprint_device_t*>(device);
    if (0 != (err = fp_device->set_notify(fp_device, BiometricsFingerprint::notify))) {
        ALOGE("Can't register fingerprint module callback, error: %d", err);
        return nullptr;
    }
    return fp_device;
}

void BiometricsFingerprint::notify(const fingerprint_msg_t *msg) {
    BiometricsFingerprint* thisPtr = static_cast<BiometricsFingerprint*>(
            BiometricsFingerprint::getInstance());
    std::lock_guard<std::mutex> lock(thisPtr->mClientCallbackMutex);
    if (thisPtr == nullptr || thisPtr->mClientCallback == nullptr) {
        ALOGE("Receiving callbacks before the client callback is registered.");
        return;
    }
    const uint64_t devId = thisPtr->getDeviceId();
    switch (msg->type) {
        case FINGERPRINT_ERROR: {
                int32_t vendorCode = 0;
                FingerprintError result = VendorErrorFilter(msg->data.error, &vendorCode);
                ALOGD("onError(%d)", result);
                if (!thisPtr->mClientCallback->onError(devId, result, vendorCode).isOk()) {
                    ALOGE("failed to invoke fingerprint onError callback");
                }
            }
            break;
        case FINGERPRINT_ACQUIRED: {
                int32_t vendorCode = 0;
                FingerprintAcquiredInfo result =
                    VendorAcquiredFilter(msg->data.acquired.acquired_info, &vendorCode);
                ALOGD("onAcquired(%d)", result);
                if (!thisPtr->mClientCallback->onAcquired(devId, result, vendorCode).isOk()) {
                    ALOGE("failed to invoke fingerprint onAcquired callback");
                }
            }
            break;
        case FINGERPRINT_TEMPLATE_ENROLLING:
            ALOGD("onEnrollResult(fid=%d, gid=%d, rem=%d)",
                msg->data.enroll.finger.fid,
                msg->data.enroll.finger.gid,
                msg->data.enroll.samples_remaining);
            if (!thisPtr->mClientCallback->onEnrollResult(devId,
                    msg->data.enroll.finger.fid,
                    msg->data.enroll.finger.gid,
                    msg->data.enroll.samples_remaining).isOk()) {
                ALOGE("failed to invoke fingerprint onEnrollResult callback");
            }
            if (msg->data.enroll.samples_remaining == 0 &&
                    msg->data.enroll.finger.fid != 0) {
                thisPtr->ledgerAdd(msg->data.enroll.finger.fid);
            }
            break;
        case FINGERPRINT_TEMPLATE_REMOVED:
            ALOGD("onRemove(fid=%d, gid=%d, rem=%d)",
                msg->data.removed.finger.fid,
                msg->data.removed.finger.gid,
                msg->data.removed.remaining_templates);
            if (!thisPtr->mClientCallback->onRemoved(devId,
                    msg->data.removed.finger.fid,
                    msg->data.removed.finger.gid,
                    msg->data.removed.remaining_templates).isOk()) {
                ALOGE("failed to invoke fingerprint onRemoved callback");
            }
            thisPtr->ledgerRemove(msg->data.removed.finger.fid);
            break;
        case FINGERPRINT_AUTHENTICATED:
            if (msg->data.authenticated.finger.fid != 0) {
                ALOGD("onAuthenticated(fid=%d, gid=%d)",
                    msg->data.authenticated.finger.fid,
                    msg->data.authenticated.finger.gid);
                const uint8_t* hat =
                    reinterpret_cast<const uint8_t *>(&msg->data.authenticated.hat);
                const hidl_vec<uint8_t> token(
                    std::vector<uint8_t>(hat, hat + sizeof(msg->data.authenticated.hat)));
                if (!thisPtr->mClientCallback->onAuthenticated(devId,
                        msg->data.authenticated.finger.fid,
                        msg->data.authenticated.finger.gid,
                        token).isOk()) {
                    ALOGE("failed to invoke fingerprint onAuthenticated callback");
                }
            } else {
                if (!thisPtr->mClientCallback->onAuthenticated(devId,
                        msg->data.authenticated.finger.fid,
                        msg->data.authenticated.finger.gid,
                        hidl_vec<uint8_t>()).isOk()) {
                    ALOGE("failed to invoke fingerprint onAuthenticated callback");
                }
            }
            break;
        case FINGERPRINT_TEMPLATE_ENUMERATING:
            break;
    }
}

}  // namespace implementation
}  // namespace V2_1
}  // namespace fingerprint
}  // namespace biometrics
}  // namespace hardware
}  // namespace android
