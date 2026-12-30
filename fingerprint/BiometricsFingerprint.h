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

#ifndef ANDROID_HARDWARE_BIOMETRICS_FINGERPRINT_V2_1_BIOMETRICSFINGERPRINT_H
#define ANDROID_HARDWARE_BIOMETRICS_FINGERPRINT_V2_1_BIOMETRICSFINGERPRINT_H

#include <stddef.h>

#include <log/log.h>
#include <android/log.h>
#include <hardware/hardware.h>
#include <hardware/fingerprint.h>
#include <hidl/MQDescriptor.h>
#include <hidl/Status.h>
#include <mutex>
#include <string>
#include <vector>
#include <android/hardware/biometrics/fingerprint/2.1/IBiometricsFingerprint.h>

namespace android {
namespace hardware {
namespace biometrics {
namespace fingerprint {
namespace V2_1 {
namespace implementation {

using ::android::hardware::biometrics::fingerprint::V2_1::IBiometricsFingerprint;
using ::android::hardware::biometrics::fingerprint::V2_1::IBiometricsFingerprintClientCallback;
using ::android::hardware::biometrics::fingerprint::V2_1::RequestStatus;
using ::android::hardware::Return;
using ::android::hardware::Void;
using ::android::hardware::hidl_vec;
using ::android::hardware::hidl_string;
using ::android::sp;

struct GfHalDevice {
    fingerprint_notify_t notify;
    uint8_t reserved[256];
};

struct GfHalOps {
    void* handle = nullptr;
    int32_t (*init)(void* dev) = nullptr;
    int32_t (*exit)(void* dev) = nullptr;
    uint64_t (*pre_enroll)(void* dev) = nullptr;
    int32_t (*enroll)(void* dev, const hw_auth_token_t* hat, uint32_t gid, uint32_t timeout_sec) = nullptr;
    int32_t (*post_enroll)(void* dev) = nullptr;
    uint64_t (*get_auth_id)(void* dev) = nullptr;
    int32_t (*cancel)(void* dev) = nullptr;
    int32_t (*enumerate)(void* dev, fingerprint_finger_id_t* results, uint32_t* max_size) = nullptr;
    int32_t (*remove)(void* dev, uint32_t gid, uint32_t fid) = nullptr;
    int32_t (*set_active_group)(void* dev, uint32_t gid) = nullptr;
    int32_t (*authenticate)(void* dev, uint64_t operation_id, uint32_t gid) = nullptr;
};

struct BiometricsFingerprint : public IBiometricsFingerprint {
public:
    BiometricsFingerprint();
    ~BiometricsFingerprint();

    static IBiometricsFingerprint* getInstance();

    Return<uint64_t> setNotify(const sp<IBiometricsFingerprintClientCallback>& clientCallback) override;
    Return<uint64_t> preEnroll() override;
    Return<RequestStatus> enroll(const hidl_array<uint8_t, 69>& hat, uint32_t gid, uint32_t timeoutSec) override;
    Return<RequestStatus> postEnroll() override;
    Return<uint64_t> getAuthenticatorId() override;
    Return<RequestStatus> cancel() override;
    Return<RequestStatus> enumerate() override;
    Return<RequestStatus> remove(uint32_t gid, uint32_t fid) override;
    Return<RequestStatus> setActiveGroup(uint32_t gid, const hidl_string& storePath) override;
    Return<RequestStatus> authenticate(uint64_t operationId, uint32_t gid) override;

private:
    static fingerprint_device_t* openHal();
    bool openGoodixHal();
    uint64_t getDeviceId() const;
    static void notify(const fingerprint_msg_t *msg);
    static Return<RequestStatus> ErrorFilter(int32_t error);
    static Return<RequestStatus> GoodixErrorFilter(int32_t error);
    static FingerprintError VendorErrorFilter(int32_t error, int32_t* vendorCode);
    static FingerprintAcquiredInfo VendorAcquiredFilter(int32_t error, int32_t* vendorCode);
    static BiometricsFingerprint* sInstance;

    std::mutex mClientCallbackMutex;
    sp<IBiometricsFingerprintClientCallback> mClientCallback;
    fingerprint_device_t *mDevice;
    bool mUseGoodix = false;
    GfHalDevice mGfDev{};
    GfHalOps mGf{};

    std::mutex mLedgerMutex;
    std::string mStorePath;
    uint32_t mGid = 0;
    std::vector<uint32_t> ledgerLoad();
    void ledgerSave(const std::vector<uint32_t>& ids);
    void ledgerAdd(uint32_t fid);
    void ledgerRemove(uint32_t fid);
};

}  // namespace implementation
}  // namespace V2_1
}  // namespace fingerprint
}  // namespace biometrics
}  // namespace hardware
}  // namespace android

#endif  // ANDROID_HARDWARE_BIOMETRICS_FINGERPRINT_V2_1_BIOMETRICSFINGERPRINT_H
