#define LOG_TAG "android.hardware.gatekeeper@1.0-service.nikel"

#include <android/hardware/gatekeeper/1.0/IGatekeeper.h>
#include <hidl/HidlTransportSupport.h>
#include <log/log.h>
#include "Gatekeeper.h"

using android::OK;
using android::sp;
using android::hardware::configureRpcThreadpool;
using android::hardware::joinRpcThreadpool;
using android::hardware::gatekeeper::V1_0::IGatekeeper;
using android::hardware::gatekeeper::V1_0::implementation::Gatekeeper;

int main() {
    configureRpcThreadpool(1, true /* callerWillJoin */);
    sp<IGatekeeper> gatekeeper = new Gatekeeper();
    if (gatekeeper->registerAsService() != OK) {
        ALOGE("Cannot register Gatekeeper HAL service.");
        return 1;
    }
    joinRpcThreadpool();
    return 0;
}
