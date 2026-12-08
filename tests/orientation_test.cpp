// SPDX-License-Identifier: GPL-3.0-only
#include "input/orientation.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>

using prospero::Orientation;
using Sensor = Orientation::Sensor;
using namespace std::chrono_literals;

constexpr Orientation::Clock::time_point start{};
constexpr Orientation::Vector flat{0, 1, 0}, still{};
constexpr Orientation::Quaternion identity{0, 0, 0, 1};

static void angle_about(const Orientation &filter, size_t axis, float angle, float tolerance = 0.001f) {
    const auto &q = filter.quaternion();
    for (size_t i = 0; i < 3; ++i) assert(std::abs(q[i] - (i == axis ? std::sin(angle / 2) : 0)) < tolerance);
    assert(std::abs(q[3] - std::cos(angle / 2)) < tolerance);
}

int main() {
    Orientation filter;
    for (int i = 0; i <= 500; ++i) {
        assert(filter.update(Sensor::accel, flat, start + i * 10ms));
        assert(filter.update(Sensor::gyro, still, start + i * 10ms + 3ms));
        assert(filter.quaternion() == identity);
    }

    // At 100 Hz, interleaved arrivals must not double the angle. Signed rotation works with gyro alone and with
    // gravity changing consistently with the motion about each pad axis.
    for (size_t axis = 0; axis < 3; ++axis) {
        for (const float rate : {-1.0f, 1.0f}) {
            Orientation gyro_only, fused;
            Orientation::Vector gyro{};
            gyro[axis] = rate;
            for (int i = 0; i <= 100; ++i) {
                const auto now = start + i * 10ms;
                const float angle = rate * i * 0.01f;
                auto gravity = flat;
                if (axis == 0) gravity = {0, std::cos(angle), -std::sin(angle)};
                if (axis == 2) gravity = {std::sin(angle), std::cos(angle), 0};
                assert(gyro_only.update(Sensor::gyro, gyro, now));
                assert(fused.update(Sensor::gyro, gyro, now));
                assert(fused.update(Sensor::accel, gravity, now));
            }
            angle_about(gyro_only, axis, rate);
            angle_about(fused, axis, rate);
        }
    }

    // Start from a wrong tilt and let gravity correct it even if the gyro stops.
    filter.reset();
    for (int i = 0; i <= 80; ++i) assert(filter.update(Sensor::gyro, {1, 0, 0}, start + i * 10ms));
    angle_about(filter, 0, 0.8f);
    for (int i = 0; i <= 500; ++i) assert(filter.update(Sensor::accel, flat, start + 1s + i * 10ms));
    angle_about(filter, 0, 0);

    // A truly upside-down start must move away from the zero of the cross product.
    filter.reset();
    for (int i = 0; i <= 1000; ++i) assert(filter.update(Sensor::accel, {0, -1, 0}, start + i * 10ms));
    assert(filter.up_in_pad()[1] < -0.999f && filter.quaternion()[3] >= 0);

    filter.reset();
    assert(filter.quaternion() == identity);
    for (int i = 0; i <= 6000; ++i) {
        const auto now = start + i * 10ms;
        assert(filter.update(Sensor::accel, flat, now));
        assert(filter.update(Sensor::gyro, {0.05f, 0, -0.04f}, now));
        assert(filter.up_in_pad()[1] > 0.999f);  // tilt stays below 2.6 degrees throughout the minute
    }
    assert(filter.up_in_pad()[1] > 0.99999f);
    filter.reset();
    assert(filter.quaternion() == identity);
    assert(filter.update(Sensor::gyro, still, start));
    assert(filter.update(Sensor::gyro, still, start + 10ms));
    assert(filter.quaternion() == identity);  // the old bias and clock were cleared too

    // A delayed arrival is capped, and a long gap cannot integrate the last rate over the silence.
    filter.reset();
    assert(filter.update(Sensor::gyro, {0, 1, 0}, start));
    assert(filter.update(Sensor::gyro, {0, 1, 0}, start + 80ms));
    angle_about(filter, 1, 0.02f);
    const auto before_gap = filter.quaternion();
    assert(filter.update(Sensor::gyro, {0, 1, 0}, start + 1s));
    assert(filter.quaternion() == before_gap);
    assert(filter.update(Sensor::gyro, {0, 1, 0}, start + 1010ms));
    angle_about(filter, 1, 0.03f);

    // Accelerometer packets keep coming, but the cached gyro rate must expire on its own.
    filter.reset();
    assert(filter.update(Sensor::gyro, {0, 1, 0}, start));
    for (int i = 1; i <= 200; ++i) assert(filter.update(Sensor::accel, flat, start + i * 10ms));
    angle_about(filter, 1, 0.1f);

    // The accelerometer can stall independently. An old flat sample must not fight gyro-only tilt indefinitely.
    filter.reset();
    assert(filter.update(Sensor::accel, flat, start));
    assert(filter.update(Sensor::gyro, still, start + 200ms));
    assert(filter.update(Sensor::gyro, {0, 0, 1}, start + 210ms));
    for (int i = 1; i <= 100; ++i) assert(filter.update(Sensor::gyro, {0, 0, 1}, start + 210ms + i * 10ms));
    angle_about(filter, 2, 1.0f);

    filter.reset();
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    assert(!filter.update(Sensor::accel, {nan, 1, 0}, start));
    assert(!filter.update(Sensor::gyro, {0, inf, 0}, start));
    assert(!filter.update(Sensor::gyro, {0, 0, std::numeric_limits<float>::max()}, start));
    assert(filter.quaternion() == identity);
    assert(filter.update(Sensor::gyro, {0, 0, 1}, start + 10ms));
    assert(!filter.update(Sensor::gyro, still, start));
    assert(filter.update(Sensor::accel, {0, 0, 0}, start + 15ms));  // free fall
    assert(filter.update(Sensor::accel, {2, 1, 0}, start + 20ms));  // linear acceleration
    assert(!filter.update(Sensor::gyro, {0, 0, nan}, start + 21ms));
    assert(filter.update(Sensor::gyro, still, start + 30ms));
    angle_about(filter, 2, 0.02f);

    std::cout << "orientation_test ok\n";
}
