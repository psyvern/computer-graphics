#pragma once

#include "types.h"

const f32 MAX_FPS = 60;

const f32 CAR_SIZE = 2.5;

const f32 MAX_SPEED = 1;
const f32 MAX_BOOST_SPEED = 4;
const f32 TURN_SPEED_MULTIPLIER = 0.5;

const f32 ACCELERATION = 0.05;
const f32 BOOST_ACCELERATION = 0.2;
const f32 TURN_ACCELERATION_MULTIPLIER = 0.5;

const f32 TURN_SPEED = 3;
const f32 AIR_ROTATION_SPEED = 3;

const f32 GRAVITY = 0.01;
const f32 DRAG = ACCELERATION / 2;
const f32 AIR_DRAG = ACCELERATION / 2;

const f32 JUMP_FORCE = 0.25;
const f32 FLIP_SPEED = 0.3;
const f32 FLIP_TIME = 30;
