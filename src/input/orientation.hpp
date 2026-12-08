// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <optional>

namespace prospero {

// Mahony, Hamel and Pflimlin, 2008 (doi:10.1109/TAC.2008.923738), Eq. 48, with gravity as the only reference.
class Orientation {
public:
    using Vector = std::array<float, 3>;
    using Quaternion = std::array<float, 4>;
    using Clock = std::chrono::steady_clock;
    enum class Sensor { accel, gyro };

    void reset() { *this = {}; }
    const Quaternion &quaternion() const { return q_; }

    // The block's measured rest is (0,1,0) and identity (docs/re/pad-input.md). We infer that q maps pad axes to
    // that flat reference frame, with positive rotation by the right-hand rule. Here we rotate +Y back into pad axes.
    Vector up_in_pad() const {
        const auto [x, y, z, w] = q_;
        return {2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x)};
    }

    // Samples are in g or rad/s. A rejected sample never replaces a reading or advances either clock.
    bool update(Sensor sensor, const Vector &value, Clock::time_point now) {
        // 100 g and 100 rad/s are well above controller ranges and bound the arithmetic for finite garbage.
        if (std::ranges::any_of(value, [](float v) { return !std::isfinite(v) || std::abs(v) > 100.0f; })) return false;
        if (last_ && now < *last_) return false;
        if (last_ && now > *last_ && now - *last_ <= timeout) {
            // Advance once over the time shared by both sensors, using the readings held over that interval.
            // Equal arrival times cost no time, and a delayed packet can account for at most two 100 Hz ticks.
            const float dt = std::min(std::chrono::duration<float>(now - *last_).count(), 0.020f);
            advance(now, dt);
        }
        last_ = now;
        (sensor == Sensor::accel ? accel_ : gyro_) = Reading{value, now};
        return true;
    }

private:
    static constexpr auto timeout = std::chrono::milliseconds(100);
    static constexpr float kp = 2.0f;
    static constexpr float ki = 0.3f;
    static constexpr float max_bias = 0.25f;

    struct Reading {
        Vector value;
        Clock::time_point at;
    };

    static Vector cross(const Vector &a, const Vector &b) {
        return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    }

    static float dot(const Vector &a, const Vector &b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

    Vector gravity_error(const Vector &accel) const {
        const float length = std::sqrt(dot(accel, accel));
        // Free fall and strong linear acceleration give a poor estimate of up.
        if (length < 0.8f || length > 1.2f) return {};
        const Vector measured{accel[0] / length, accel[1] / length, accel[2] / length};
        const Vector predicted = up_in_pad();
        const Vector error = cross(measured, predicted);
        // The cross product vanishes at the upside-down equilibrium. Pick a perpendicular axis to start correcting.
        if (dot(measured, predicted) < 0 && dot(error, error) < 1e-8f)
            return cross(measured, std::abs(measured[0]) < 0.9f ? Vector{1, 0, 0} : Vector{0, 0, 1});
        return error;
    }

    void advance(Clock::time_point now, float dt) {
        const bool has_gyro = gyro_ && now - gyro_->at <= timeout;
        const bool has_accel = accel_ && now - accel_->at <= timeout;
        const Vector error = has_accel ? gravity_error(accel_->value) : Vector{};
        Vector rate{};
        for (std::size_t i = 0; i < rate.size(); ++i) {
            // Without a fresh gyro, gravity can still correct tilt, but there is no rate to learn a bias from.
            if (has_gyro) {
                rate[i] = gyro_->value[i] - bias_[i];
                bias_[i] = std::clamp(bias_[i] - ki * error[i] * dt, -max_bias, max_bias);
            }
            rate[i] += kp * error[i];
        }
        // q' = q * (rate, 0) / 2. Normalize the Euler step and keep w nonnegative as advised in pad-input.md.
        const auto [x, y, z, w] = q_;
        const auto [rx, ry, rz] = rate;
        const float half_dt = 0.5f * dt;
        q_ = {x + half_dt * (w * rx + y * rz - z * ry), y + half_dt * (w * ry + z * rx - x * rz),
              z + half_dt * (w * rz + x * ry - y * rx), w - half_dt * (x * rx + y * ry + z * rz)};
        const auto [nx, ny, nz, nw] = q_;
        const float inverse = std::copysign(1.0f / std::sqrt(nx * nx + ny * ny + nz * nz + nw * nw), nw);
        for (auto &component : q_) component *= inverse;
    }

    Quaternion q_{0, 0, 0, 1};
    Vector bias_{};
    std::optional<Reading> accel_;
    std::optional<Reading> gyro_;
    std::optional<Clock::time_point> last_;
};

}  // namespace prospero
