import "source/tuning" for Tuning
import "source/hangar" for Hangar
import "source/ui" for Ui

class Space {
  static world {
    var world = World.new()
    world.sunDirection = Tuning.lightDirection
    world.sunColor = Tuning.lightColor
    world.ambient = Tuning.ambient
    world.bounce = Tuning.ambient
    world.fogColor = Vec3.new(0.024, 0.031, 0.102)
    world.fogStart = 120
    world.fogEnd = 260
    world.clear = Tuning.space
    return world
  }

  static menuCamera() {
    Camera.fov = 50
    Camera.clearTarget()
    Camera.position = Vec3.new(0, 0.3, -11)
    Camera.lookAt(Vec3.zero)
  }

  static pulse(clock) { 1 + Math.sin(clock * 6) * 0.15 }

  static choice(y, choice, clock) {
    var lit = Vec4.white
    Ui.arrow(-1.6, y, 0.3 * (choice == 0 ? pulse(clock) : 0.8), choice == 0 ? Hangar.green : Hangar.grey)
    for (i in 0...3) Ui.block(1.6 + (i - 1) * 0.35, y + 0.1 + i * 0.1, 0, Vec3.new(0.25, 0.3 + i * 0.25, 0.2), choice == 1 ? Hangar.gold : Hangar.grey)
    Ui.frame(choice == 0 ? -1.6 : 1.6, y + 0.1, 1.8, 1.6, 0.06, lit)
  }

  static toggled(choice) {
    if (Input.pressed(0, Button.up) || Input.pressed(0, Button.down)) return 1 - choice
    return choice
  }
}
