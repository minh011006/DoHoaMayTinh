#include "robot_arm.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

namespace robot {
namespace {

constexpr double radians = 3.14159265358979323846 / 180.0;
constexpr double pickupAngle = 32.0;
constexpr double trayAngle = -42.0;
constexpr double reach = 2.05;
constexpr Pose home{-8.0, 65.0, -100.0, -55.0, 1.0};

// These angles place the jaw center at y=1.24 for travel, y=0.18 at pickup
// and y=0.26 on the tray. The three pitch angles add up to -90 degrees.
constexpr Pose pickupHigh{pickupAngle, 58.1255, -67.0356, -81.0899, 1.0};
constexpr Pose pickupLow{pickupAngle, 38.2339, -83.7428, -44.4911, 1.0};
constexpr Pose trayHigh{trayAngle, 58.1255, -67.0356, -81.0899, 1.0};
constexpr Pose trayLow{trayAngle, 40.4585, -83.7183, -46.7402, 1.0};

constexpr Pose jawsClosed(Pose pose) {
    pose.opening = 0.0;
    return pose;
}

struct Step {
    Pose target;
    double duration;
    const char* label;
};

constexpr std::array<Step, 9> steps{{
    {pickupHigh, 0.95, "Turning toward the block"},
    {pickupLow, 0.90, "Lowering to pick up"},
    {jawsClosed(pickupLow), 0.55, "Closing the gripper"},
    {jawsClosed(pickupHigh), 0.90, "Lifting the block"},
    {jawsClosed(trayHigh), 1.35, "Carrying the block to the tray"},
    {jawsClosed(trayLow), 0.90, "Lowering into the tray"},
    {trayLow, 0.55, "Opening the gripper"},
    {trayHigh, 0.70, "Retracting above the tray"},
    {home, 0.85, "Returning to the start pose"},
}};

Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 operator*(Vec3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

Vec3 worldDirection(const Frame& frame, Vec3 local) {
    return frame.x * local.x + frame.y * local.y + frame.z * local.z;
}

Vec3 localDirection(const Frame& frame, Vec3 world) {
    return {dot(world, frame.x), dot(world, frame.y), dot(world, frame.z)};
}

double blockHalfExtent(const Frame& block, Vec3 axis) {
    return blockSize / 2.0 * (std::abs(dot(block.x, axis)) +
        std::abs(dot(block.y, axis)) + std::abs(dot(block.z, axis)));
}

std::optional<double> contactOpening(const Frame& gripper, const Frame& block) {
    const Vec3 center = localDirection(gripper, block.origin - gripper.origin);
    const auto coversPad = [](double offset, double halfExtent, double padSize) {
        const double halfPad = padSize / 2.0;
        const double overlap = std::min(halfPad, offset + halfExtent) -
            std::max(-halfPad, offset - halfExtent);
        return overlap >= 0.65 * padSize;
    };
    // Check contact along the pad face and keep the block between the opposing jaws.
    if (!coversPad(center.x - padCenter, blockHalfExtent(block, gripper.x), padLength) ||
        !coversPad(center.y, blockHalfExtent(block, gripper.y), padHeight) ||
        std::abs(center.z) > fingerThickness / 2.0) {
        return std::nullopt;
    }
    const double neededGap = 2.0 * (blockHalfExtent(block, gripper.z) + std::abs(center.z));
    return (neededGap - closedGap) / (openGap - closedGap);
}

Frame pitched(Frame frame, double degrees) {
    const double c = std::cos(degrees * radians);
    const double s = std::sin(degrees * radians);
    const Vec3 x = frame.x * c + frame.y * s;
    const Vec3 y = frame.y * c - frame.x * s;
    frame.x = x;
    frame.y = y;
    return frame;
}

Vec3 station(double angle, double height) {
    return {reach * std::cos(angle * radians), height, -reach * std::sin(angle * radians)};
}

bool aboveTray(Vec3 point) {
    const Vec3 center = trayCenter();
    return std::abs(point.x - center.x) < 0.28 && std::abs(point.z - center.z) < 0.23;
}

Pose interpolate(const Pose& from, const Pose& to, double t) {
    const double eased = t * t * (3.0 - 2.0 * t);
    const auto value = [eased](double a, double b) { return a + (b - a) * eased; };
    return {value(from.base, to.base), value(from.shoulder, to.shoulder),
            value(from.elbow, to.elbow), value(from.wrist, to.wrist),
            value(from.opening, to.opening)};
}

}  // namespace

Vec3 Frame::point(Vec3 local) const { return origin + worldDirection(*this, local); }
Vec3 pickupCenter() { return station(pickupAngle, blockSize / 2.0); }
Vec3 trayCenter() { return station(trayAngle, trayFloor); }
Vec3 gripCenter(const Frame& gripper) { return gripper.point({gripReach, 0.0, 0.0}); }

ArmFrames armFrames(const Pose& pose) {
    const double c = std::cos(pose.base * radians);
    const double s = std::sin(pose.base * radians);
    Frame base{{0.0, 0.0, 0.0}, {c, 0.0, -s}, {0.0, 1.0, 0.0}, {s, 0.0, c}};
    Frame shoulder = pitched(base, pose.shoulder);
    shoulder.origin = base.point({0.0, shoulderHeight, 0.0});
    Frame elbow = pitched(shoulder, pose.elbow);
    elbow.origin = shoulder.point({upperLength, 0.0, 0.0});
    Frame gripper = pitched(elbow, pose.wrist);
    gripper.origin = elbow.point({forearmLength, 0.0, 0.0});
    return {base, shoulder, elbow, gripper};
}

Simulation::Simulation() { reset(); }

void Simulation::reset() {
    pose_ = home;
    object_ = Frame{pickupCenter()};
    objectState_ = ObjectState::AtPickup;
    running_ = false;
    stage_ = 0;
    elapsed_ = 0.0;
    fallSpeed_ = 0.0;
    graspOpening_ = 0.0;
}

void Simulation::adjust(Joint joint, double delta) {
    if (running_) {
        return;
    }
    Pose next = pose_;
    switch (joint) {
    case Joint::Base: next.base = std::clamp(next.base + delta, -165.0, 165.0); break;
    case Joint::Shoulder: next.shoulder = std::clamp(next.shoulder + delta, -10.0, 100.0); break;
    case Joint::Elbow: next.elbow = std::clamp(next.elbow + delta, -135.0, 25.0); break;
    case Joint::Wrist: next.wrist = std::clamp(next.wrist + delta, -110.0, 110.0); break;
    case Joint::Gripper: next.opening = std::clamp(next.opening + delta, 0.0, 1.0); break;
    }
    applyPose(next);
}

bool Simulation::startAuto() {
    if (running_ || objectState_ != ObjectState::AtPickup) {
        return false;
    }
    phaseStart_ = pose_;
    stage_ = 0;
    elapsed_ = 0.0;
    running_ = true;
    return true;
}

void Simulation::applyPose(const Pose& next) {
    const double oldOpening = pose_.opening;
    pose_ = next;
    const Frame gripper = armFrames(pose_).gripper;

    if (pose_.opening < oldOpening && objectState_ != ObjectState::Held &&
        objectState_ != ObjectState::Falling) {
        const auto contact = contactOpening(gripper, object_);
        constexpr double tolerance = 1e-9;
        if (contact && *contact < 1.0 - tolerance &&
            *contact <= oldOpening + tolerance && *contact >= pose_.opening - tolerance) {
            graspOpening_ = std::clamp(*contact, 0.0, 1.0);
            inGripper_ = {localDirection(gripper, object_.origin - gripper.origin),
                          localDirection(gripper, object_.x), localDirection(gripper, object_.y),
                          localDirection(gripper, object_.z)};
            objectState_ = ObjectState::Held;
        }
    }

    if (objectState_ == ObjectState::Held) {
        object_ = {gripper.point(inGripper_.origin), worldDirection(gripper, inGripper_.x),
                   worldDirection(gripper, inGripper_.y), worldDirection(gripper, inGripper_.z)};
        if (pose_.opening > oldOpening && pose_.opening > graspOpening_) {
            objectState_ = ObjectState::Falling;
            fallSpeed_ = 0.0;
        } else {
            // Hold the physical jaw gap when either control path requests further closing.
            pose_.opening = graspOpening_;
        }
    }
}

void Simulation::settleBlock(double seconds) {
    if (objectState_ != ObjectState::Falling) {
        return;
    }
    const bool inTray = aboveTray(object_.origin);
    const double halfHeight = blockHalfExtent(object_, {0.0, 1.0, 0.0});
    const double floor = (inTray ? trayFloor : 0.0) + halfHeight;
    constexpr double gravity = 9.8;
    object_.origin.y -= fallSpeed_ * seconds + gravity * seconds * seconds / 2.0;
    fallSpeed_ += gravity * seconds;
    if (object_.origin.y <= floor) {
        object_.origin.y = floor;
        objectState_ = inTray ? ObjectState::InTray : ObjectState::OnTable;
    }
}

void Simulation::advance(double seconds) {
    while (running_ && seconds > 0.0) {
        const Step& step = steps[stage_];
        const double remaining = step.duration - elapsed_;
        if (seconds < remaining) {
            elapsed_ += seconds;
            applyPose(interpolate(phaseStart_, step.target, elapsed_ / step.duration));
            settleBlock(seconds);
            return;
        }
        applyPose(step.target);
        settleBlock(remaining);
        seconds -= remaining;
        elapsed_ = 0.0;
        phaseStart_ = pose_;
        running_ = ++stage_ < steps.size();
    }
    if (seconds > 0.0) {
        settleBlock(seconds);
    }
}

const char* Simulation::phase() const {
    if (running_) {
        return steps[stage_].label;
    }
    return stage_ == steps.size() ? "Cycle complete - R to reset" : "Manual control - Space for demo";
}

}  // namespace robot
