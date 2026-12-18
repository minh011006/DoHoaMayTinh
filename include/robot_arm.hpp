#pragma once

#include <cstddef>

namespace robot {

struct Vec3 {
    double x;
    double y;
    double z;
};

struct Frame {
    Vec3 origin{0.0, 0.0, 0.0};
    Vec3 x{1.0, 0.0, 0.0};
    Vec3 y{0.0, 1.0, 0.0};
    Vec3 z{0.0, 0.0, 1.0};

    Vec3 point(Vec3 local) const;
};

struct Pose {
    double base;
    double shoulder;
    double elbow;
    double wrist;
    double opening;
};

struct ArmFrames {
    Frame base;
    Frame shoulder;
    Frame elbow;
    Frame gripper;
};

enum class Joint { Base, Shoulder, Elbow, Wrist, Gripper };
enum class ObjectState { AtPickup, Held, Falling, InTray, OnTable };

inline constexpr double shoulderHeight = 0.67;
inline constexpr double upperLength = 1.45;
inline constexpr double forearmLength = 1.30;
inline constexpr double gripReach = 0.46;
inline constexpr double blockSize = 0.36;
inline constexpr double trayFloor = 0.08;
inline constexpr double closedGap = blockSize;
inline constexpr double openGap = 0.68;
inline constexpr double fingerThickness = 0.086;
inline constexpr double padCenter = 0.50;
inline constexpr double padLength = 0.16;
inline constexpr double padHeight = 0.145;

inline double fingerGap(double opening) { return closedGap + (openGap - closedGap) * opening; }

Vec3 pickupCenter();
Vec3 trayCenter();
ArmFrames armFrames(const Pose& pose);
Vec3 gripCenter(const Frame& gripper);

class Simulation {
public:
    Simulation();

    void reset();
    void adjust(Joint joint, double delta);
    bool startAuto();
    void advance(double seconds);

    const Pose& pose() const { return pose_; }
    const Frame& object() const { return object_; }
    ObjectState objectState() const { return objectState_; }
    bool running() const { return running_; }
    const char* phase() const;

private:
    void applyPose(const Pose& next);
    void settleBlock(double seconds);

    Pose pose_{};
    Pose phaseStart_{};
    Frame object_{};
    Frame inGripper_{};
    ObjectState objectState_ = ObjectState::AtPickup;
    bool running_ = false;
    std::size_t stage_ = 0;
    double elapsed_ = 0.0;
    double fallSpeed_ = 0.0;
    double graspOpening_ = 0.0;
};

}  // namespace robot
