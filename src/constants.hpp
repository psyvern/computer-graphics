#pragma once

#include "types.h"

constexpr f32 MAX_FPS = 60;

const f32 CAR_SIZE = 2.5;

const f32 MAX_SPEED = 0.3;
const f32 MAX_BOOST_SPEED = 0.6;
const f32 TURN_SPEED_MULTIPLIER = 1.0;

const f32 ACCELERATION = 0.05;
const f32 BOOST_ACCELERATION = 0.2;
const f32 TURN_ACCELERATION_MULTIPLIER = 0.5;

const f32 DRAG = ACCELERATION / 2;
const f32 AIR_DRAG = ACCELERATION / 2;

const f32 FLIP_TIME = 30;

const float OBSTACLE_RENDER_RANGE = 100.0f;
const float OBSTACLE_COLLISION_RANGE = 20.0f; 
