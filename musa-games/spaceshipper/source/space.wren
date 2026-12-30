import "source/tuning" for Tuning
import "source/progress" for Progress
import "source/fx" for Fx
import "source/music" for Music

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
}

class MenuScene is Scene {
  construct new() {
    super()
  }

  setup() {
    _progress = Progress.open()
    _fx = Fx.new()
    _clock = 0
    Camera.fov = 50
    Camera.clearTarget()
    Camera.position = Vec3.new(0, 0.3, -11)
    Camera.lookAt(Vec3.zero)
  }

  progress { _progress }
  track { "menu" }
  clock { _clock }
  world() { Space.world }

  update(dt) {
    _clock = _clock + dt
    Music.tick(track, dt)
    _fx.scroll = 0.3
    _fx.update(dt)
  }

  draw() {
    _fx.anchor = 0
    _fx.drawBackground()
    Draw.vignette(0.6)
  }

  save() { [_fx.save(), _clock] }

  load(state) {
    _progress = Progress.open()
    _fx.load(state[0])
    _clock = state[1]
  }
}
