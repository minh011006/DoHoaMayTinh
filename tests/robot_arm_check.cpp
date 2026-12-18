#include "robot_arm.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {

double distance(robot::Vec3 a, robot::Vec3 b) {
    return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
}

void require(bool condition, const char* failure) {
    if (!condition) {
        throw std::runtime_error(failure);
    }
}

void checkHierarchy() {
    robot::Pose pose{0, 42, -76, -56, 1};
    const auto first = robot::armFrames(pose);
    require(distance(first.elbow.origin, first.shoulder.point({robot::upperLength, 0, 0})) < 1e-12,
            "Elbow is disconnected from shoulder");
    require(distance(first.gripper.origin, first.elbow.point({robot::forearmLength, 0, 0})) < 1e-12,
            "Gripper is disconnected from elbow");
    pose.base = 90;
    const auto a = robot::gripCenter(first.gripper);
    const auto b = robot::gripCenter(robot::armFrames(pose).gripper);
    require(distance({a.z, a.y, -a.x}, b) < 1e-12, "Base did not rotate the entire arm");
}

void checkManualGrip() {
    using robot::Joint;
    using robot::ObjectState;
    robot::Simulation sim;
    const auto close = [&] { sim.adjust(Joint::Gripper, -1.0); };
    const auto open = [&] { sim.adjust(Joint::Gripper, 1.0); };
    const auto pickup = sim.object().origin;

    close();
    require(sim.pose().opening == 0.0 && sim.objectState() == ObjectState::AtPickup,
            "Closing out of reach should shut the empty jaws");
    sim.adjust(Joint::Base, 35.0);
    sim.adjust(Joint::Elbow, 15.0);
    sim.adjust(Joint::Wrist, 10.0);
    sim.adjust(Joint::Shoulder, -25.0);
    open();
    close();
    require(sim.objectState() == ObjectState::AtPickup && distance(sim.object().origin, pickup) < 1e-12,
            "The block outside one jaw was grabbed");
    open();
    sim.adjust(Joint::Base, 5.0);
    sim.adjust(Joint::Shoulder, 5.0);
    sim.adjust(Joint::Wrist, -5.0);
    close();
    require(sim.objectState() == ObjectState::AtPickup, "The block below the pads was grabbed");

    open();
    sim.adjust(Joint::Shoulder, -5.0);
    sim.adjust(Joint::Elbow, 5.0);
    // Both pads overlap the block at this keyboard pose, even though its center is past the pad tip.
    close();
    require(sim.objectState() == ObjectState::Held && distance(sim.object().origin, pickup) < 1e-12,
            "A block between the jaws should be grasped without snapping");
    const double gap = robot::fingerGap(sim.pose().opening);
    require(gap > 0.49 && gap < 0.51, "Jaws should stop at the block's projected width");

    sim.adjust(Joint::Shoulder, 5.0);
    require(sim.objectState() == ObjectState::Held && sim.object().origin.y > pickup.y + 0.08,
            "One shoulder key step should lift the block without losing the grip");
    sim.adjust(Joint::Shoulder, 10.0);
    sim.adjust(Joint::Wrist, -15.0);
    sim.adjust(Joint::Base, -75.0);
    require(sim.objectState() == ObjectState::Held && sim.object().origin.y > 0.65,
            "Manual joint control did not carry the held block");
    sim.adjust(Joint::Shoulder, -10.0);
    sim.adjust(Joint::Wrist, 10.0);
    const auto release = sim.object().origin;
    open();
    require(sim.pose().opening == 1.0 && sim.objectState() == ObjectState::Falling &&
            distance(sim.object().origin, release) < 1e-12, "Opening should release at the current pose");
    sim.adjust(Joint::Shoulder, 20.0);
    sim.advance(1.0);
    require(sim.objectState() == ObjectState::InTray &&
            distance(sim.object().origin, {release.x, robot::trayFloor + robot::blockSize / 2.0,
                                           release.z}) < 1e-12,
            "The released block should settle vertically without following the arm");
}

void checkCycle(robot::Simulation& sim) {
    using robot::ObjectState;
    require(sim.startAuto(), "Could not start automatic cycle");
    auto previous = sim.object().origin;
    bool gripped = false;
    bool lifted = false;
    bool carried = false;
    bool seated = false;
    robot::Vec3 landing{};
    for (int frame = 0; frame < 1000 && sim.running(); ++frame) {
        sim.advance(0.01);
        const auto current = sim.object().origin;
        require(distance(previous, current) < 0.08, "Block jumped between animation steps");
        previous = current;
        if (sim.objectState() == ObjectState::Held) {
            gripped = true;
            lifted |= current.y > 1.10;
            carried |= current.z > 1.0 && current.y > 1.10;
            require(distance(current, robot::gripCenter(robot::armFrames(sim.pose()).gripper)) < 0.001,
                    "The grasped block did not follow the gripper");
        }
        if (sim.objectState() == ObjectState::InTray) {
            if (!seated) {
                landing = current;
                seated = true;
            }
            require(distance(landing, current) < 1e-12, "The block followed the gripper after release");
        }
    }
    const auto tray = robot::trayCenter();
    require(!sim.running() && gripped && lifted && carried && seated, "Incomplete automatic cycle");
    require(distance(landing, {tray.x, tray.y + robot::blockSize / 2.0, tray.z}) < 0.001,
            "The block did not land in the tray");
    require(distance(robot::gripCenter(robot::armFrames(sim.pose()).gripper), landing) > 0.5,
            "The arm did not retract");
}

}  // namespace

int main() {
    try {
        checkHierarchy();
        checkManualGrip();
        robot::Simulation sim;
        checkCycle(sim);
        sim.reset();
        require(distance(sim.object().origin, robot::pickupCenter()) < 1e-12, "Reset misplaced the block");
        checkCycle(sim);
        std::cout << "PASS: hierarchy, manual grasp bounds and release, automatic cycle and replay\n";
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
