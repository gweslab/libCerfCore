#pragma once

#include <cerfcore/core/service.h>
#include <cerfcore/host/battery.h>
#include <cerfcore/host/machine_indicators.h>

#include <string>

namespace cerfcore {

class CasioJx530Battery : public Service {
public:
    using Service::Service;

    bool ShouldRegister() override;
    void OnReady() override;

    bool ChargeComplete() const { return !battery_.Charging(); }
    bool Powered() const;

private:
    class ChargeLed final : public MachineLamp {
    public:
        explicit ChargeLed(const Battery& battery) : battery_(battery) {}

        std::string ObjectId() const override { return "charge_led"; }
        static constexpr char kObjectName[] = "Charge LED";
        std::string ObjectName() const override { return kObjectName; }
        LampState   Lamp() const override;

        using MachineLamp::Refresh;

    private:
        const Battery& battery_;
    };

    void DrivePowerPins();

    Battery   battery_{emu_};
    ChargeLed charge_led_{battery_};
};

}
