#pragma once

#include "../core/service.h"
#include "host_pointer_event.h"
#include "host_pointer_input_lock.h"
#include "pointer_source.h"

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>

namespace cerfcore {

class TouchContacts {
public:
    static constexpr uint8_t kMaxContacts = 10u;

    virtual void ContactDown(uint8_t contact, int x, int y) = 0;
    virtual void ContactMove(uint8_t contact, int x, int y) = 0;
    virtual void ContactUp(uint8_t contact)                 = 0;

protected:
    ~TouchContacts() = default;
};

enum class ContactRoute : uint8_t { kTaken, kNotTaken, kHeldByOther, kAlreadyDown };

class TouchInput : public Service, public PointerSource {
public:
    using Service::Service;
    ~TouchInput() override = default;

    void OnPenDown    (int x, int y);
    void OnPenMove    (int x, int y);
    void OnPenUp      (int x, int y);
    void OnCaptureLost();

    virtual TouchContacts* Contacts() { return nullptr; }
    ContactRoute OnContact(uint32_t producer, uint8_t contact, HostPointerEvent::Kind kind, int x, int y);
    void OnContactsLost();
    void OnContactsLost(uint32_t producer);

    void OnPenDown(const HostPointerInputLock::Hold& hold, int x, int y);
    void OnPenMove(const HostPointerInputLock::Hold& hold, int x, int y);
    void OnPenUp  (const HostPointerInputLock::Hold& hold, int x, int y);
    void ReleaseHeld(const HostPointerInputLock::Hold& hold);

    static constexpr char kSourceName[] = "Stock stylus";
    std::string    SourceId()         const override { return "stylus"; }
    std::string    SourceName()       const override { return kSourceName; }
    int            SourcePriority()   const override { return 0; }
    PointerKind    Kind()             const override { return PointerKind::Stylus; }

    virtual std::chrono::seconds BootCalibrationWindow() const { return std::chrono::seconds{60}; }

protected:
    virtual void PenDown    (int x, int y) = 0;
    virtual void PenMove    (int x, int y) = 0;
    virtual void PenUp      (int x, int y) = 0;
    virtual void CaptureLost()             = 0;

private:
    HostPointerInputLock& Lock() const;
    void Down(int x, int y);
    void Move(int x, int y);
    void Up(int x, int y);
    void Lost();
    void Contact(TouchContacts& sink, uint8_t contact, HostPointerEvent::Kind kind, int x, int y);
    void LiftContacts(uint32_t mask);

    std::atomic<bool>     pen_held_{false};
    std::atomic<uint32_t> contacts_held_{0u};
    std::array<uint32_t, TouchContacts::kMaxContacts> contact_owner_{};
};

}
