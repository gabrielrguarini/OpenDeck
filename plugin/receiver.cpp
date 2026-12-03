#include "Spout.h"

void* openReceiver(const char* name) {
    auto* receiver = new Spout;
    receiver->SetReceiverName(name);
    return receiver;
}
bool bindFrame(void* ptr) {
    auto& receiver = *static_cast<Spout*>(ptr);
    return receiver.ReceiveTexture() && receiver.BindSharedTexture();
}
void unbindFrame(void* ptr) { static_cast<Spout*>(ptr)->UnBindSharedTexture(); }
void closeReceiver(void* ptr) {
    auto* receiver = static_cast<Spout*>(ptr);
    receiver->ReleaseReceiver();
    delete receiver;
}
