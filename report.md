# Project Report

## 1. Project Overview & Alignment with Course Topic
* **Application Concept:** A 3D arcade-style racing game built in C++ with OpenGL (GLFW, GLEW, GLM, Assimp) where the player drives a car along a 3D generated circuit populated with interactive/obstacle track elements (tire stacks, speed boosters, anti-boosters, and barriers).
* **Procedural Track Generation:** The racing track is dynamically generated at runtime from a randomized 3D Bezier/spline path producing a unique circuit on every run.

---

## 2. Playable Application & Minimal Game Logic
* **Game States & Menus:** The application implements a complete game loop (`update()` and `render()` capped at 60 FPS) with distinct states:
  * **Menu:** Allows starting the race and cycling through three difficulty levels (`Easy`, `Medium`, `Hard`), which scale the vehicle's top speed multiplier (`1.0x`, `1.5x`, `2.0x`).
  * **Active Gameplay:** Real-time driving physics including forward/reverse acceleration, steering, jumping and mid-air flips, gravity, and continuous road-surface projection that keeps the car aligned with the track's position and banking.
  * **Pause Menu:** Allows pausing/resuming gameplay (`P`), stepping frame-by-frame (`L`) for debugging, or quitting the application.

---

## 3. Input Event Handling (Keyboard & Mouse)
* **Keyboard Controls :**
  * **Driving:** `W` / `S` for throttle and braking/reverse; `A` / `D` for steering (and mid-air roll/yaw); `Space` for jumping and triggering mid-air aerial flips.
  * **Camera:** `Up` / `Down` / `Left` / `Right` arrow keys to adjust camera angle/elevation; `R` to reset vehicle orientation; `P` to toggle the pause menu; `Enter` to start from the title screen; `Esc` to exit.
* **Mouse Controls:**
  * Tracks cursor position in GUI coordinates to highlight hovered UI buttons (`PLAY`, `DIFFICULTY`, `RESUME`, `QUIT GAME`) and detects single-click transitions to trigger menu actions.
* **Gamepad Support:** Also polls connected joysticks (`glfwJoystickPresent`) for analog steering/throttle and button actions.

---

## 4. Geometric Transformations & Animation
* **Model-View-Projection (MVP) Pipeline:** Every rendered entity computes a 4×4 model matrix combining translation, quaternion rotation, and non-uniform/uniform scaling , multiplied by the view  and perspective projection matrices.
* **Vehicle & Hierarchical Wheel Animation:**
  * The car's position and quaternion orientation dynamically update every frame to follow the 3D curvature and tilt of the procedurally generated track.
  * The four wheels are rendered using hierarchical transformations, inheriting the car's world transform while the two front wheels rotate locally around the Y-axis based on steering input.
* **Track-Aligned Props & Rotating Objects:**
  * Trackside and on-track assets (tire stacks, booster pads, and anti-booster pads) are positioned at sampled track nodes and oriented tangent to the road.
* **Dynamic Chase Camera:** Smoothly interpolates its yaw toward the car's heading when grounded and computes offset position and look-at target vectors around the car.

---

## 5. 3D Models, Placeholders & Textures
  * Custom Blender-modeled track props (car, wheels, tire stack, boosters and square wall blocks) exported with triangulated faces, normals, and UV maps. Each is associated to a 2D texture.
