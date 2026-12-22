// Copyright (c) 2026 Jiraiya43
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// The steering wheel's phone key, pressed while Android Auto is on screen: Android Auto's phone app, without iDrive
// opening its own phone page over it. Heard as the voice key is (voice_key.hpp). Pure; tests/test_voice_key.cpp.
//
// What the car's files show (HmiMain3D and libhmicom of software 202111011321):
//   - CHmiControlElementsMFLController::onTelephoneButtonStatus sends the phone key as CHmiMFLControllerEvent key
//     0x39: its press, the same press marked long after 750 ms if still held, then its release.
//   - CHmiCommunicationApplication::onMFLEvent, a listener of the group like the app's (id 0xFFFF, adjustment 0),
//     registered by CHmiCommunicationApplication::init on its thread's proc unit, acts on the PRESS, unlike the voice
//     dialog: it opens the page of the phone's state (CHmiPhoneStateService::getInterferenceStateIDFromPhoneState).
//     Without a phone paired with the car that is page 666 (0x29A), "no phone connected", whatever is on screen.
//   - The dispatcher calls the listeners in the order they were added (CHmiDispatcher::_addListener_nolock appends,
//     _delegateEvent walks the list), and skips one taken off earlier in the same event.
// So iDrive's listener can be taken off at the press itself only if the app's comes first. When the hook is armed,
// after the app's own listener is added, iDrive's, if already there, is taken off and added again: it is then behind.
// At a press with Android Auto on screen it is taken off, and the service told; at the first press with Android Auto
// off screen, or during a call of iDrive's, it is added again, behind, and hears that very press.
#ifndef ENTRY_AAD_HMIAPP_PHONE_KEY_HPP
#define ENTRY_AAD_HMIAPP_PHONE_KEY_HPP

#include "voice_key.hpp"

namespace evo {
namespace app {

const uint32_t kMflPhoneKey = 0x39;  // the steering wheel's phone key

// As voiceKeyEvent, for the phone key: one of VoiceKeyEvent, -1 for anything else.
inline int phoneKeyEvent(const void* event, uint32_t key) {
    return mflKeyEvent(event, key, kMflPhoneKey);
}

// What was done with iDrive's phone listener.
enum PhoneListenerResult {
    kPhoneNotSet = 0,     // nothing to do it with (not found when the hook was armed)
    kPhoneNotListed = 1,  // the dispatcher does not list it, or its object is of another class
    kPhoneBehind = 2,     // when armed: now behind the app's
    kPhoneSetAside = 3,   // a press that is Android Auto's: taken off now
    kPhoneAside = 4,      // likewise: already off
    kPhoneGivenBack = 5,  // a press that is iDrive's: given back now
    kPhoneLeft = 6,       // likewise: in place
};

inline const char* phoneListenerName(int result) {
    switch (result) {
        case kPhoneNotSet:
            return "iDrive's phone page not known: it may open";
        case kPhoneNotListed:
            return "iDrive's phone page not listed on this proc unit: it may open";
        case kPhoneBehind:
            return "iDrive's phone page heard after the app";
        case kPhoneSetAside:
            return "iDrive's phone page set aside";
        case kPhoneAside:
            return "iDrive's phone page already aside";
        case kPhoneGivenBack:
            return "iDrive's phone page given back";
        case kPhoneLeft:
            return "left to iDrive's phone page";
        default:
            return "?";
    }
}

// iDrive's phone listener on the app's proc unit. Its object has no exported pointer: it is the one the dispatcher
// lists with that function, taken only with its class's own vptr. One thread, the proc unit's: putBehind from onInit,
// onPress from inside the dispatch of the phone key's press.
class PhoneKeyListener {
public:
    PhoneKeyListener()
        : unit_(nullptr),
          reg_(nullptr),
          unreg_(nullptr),
          dispatcher_(nullptr),
          group_(0),
          vptr_(nullptr),
          function_(0),
          aside_(nullptr) {}

    // vptr: the address point of that class's vtable. False when an argument is missing (the key then stays iDrive's).
    bool set(void* unit, EventListenerFn reg, EventListenerFn unreg, const void* dispatcher, uint16_t group,
             const void* vptr, uintptr_t function) {
        if (!unit || !reg || !unreg || !dispatcher || !group || !vptr || !function) {
            return false;
        }
        unit_ = unit;
        reg_ = reg;
        unreg_ = unreg;
        dispatcher_ = dispatcher;
        group_ = group;
        vptr_ = vptr;
        function_ = function;
        return true;
    }

    // Once the app's own listener is added, outside any event of the group.
    int putBehind() {
        if (!unit_) {
            return kPhoneNotSet;
        }
        void* const target = listed();
        if (!target) {
            return kPhoneNotListed;  // added later, if at all: behind then
        }
        unreg_(unit_, target, function_, 0, group_, kAnyEventId);
        reg_(unit_, target, function_, 0, group_, kAnyEventId);
        return kPhoneBehind;
    }

    // At each press of the phone key (kVoiceDown). ours: Android Auto on screen, and no call of iDrive's.
    int onPress(bool ours) {
        if (!unit_) {
            return kPhoneNotSet;
        }
        void* const target = listed();
        if (ours) {
            if (target) {
                unreg_(unit_, target, function_, 0, group_, kAnyEventId);  // effective for the rest of this event
                aside_ = target;
                return kPhoneSetAside;
            }
            return aside_ ? kPhoneAside : kPhoneNotListed;
        }
        void* const back = aside_;
        aside_ = nullptr;
        if (target) {
            return kPhoneLeft;
        }
        if (!back || loadAt<const void*>(back, 0) != vptr_) {
            return kPhoneNotListed;
        }
        reg_(unit_, back, function_, 0, group_, kAnyEventId);  // appended: hears this press, which it acts on
        return kPhoneGivenBack;
    }

private:
    PhoneKeyListener(const PhoneKeyListener&);
    PhoneKeyListener& operator=(const PhoneKeyListener&);
    void* listed() const {
        void* const target = dispatcherTarget(dispatcher_, skipEventKey(group_), nullptr, function_);
        return target && loadAt<const void*>(target, 0) == vptr_ ? target : nullptr;
    }
    void* unit_;
    EventListenerFn reg_;
    EventListenerFn unreg_;
    const void* dispatcher_;
    uint16_t group_;
    const void* vptr_;
    uintptr_t function_;
    void* aside_;  // the object taken off, until given back
};

}  // namespace app
}  // namespace evo

#endif  // ENTRY_AAD_HMIAPP_PHONE_KEY_HPP
