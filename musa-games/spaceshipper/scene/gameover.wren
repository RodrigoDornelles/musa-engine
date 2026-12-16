import "source/progress" for Progress
import "source/hangar" for Hangar
import "source/fx" for Fx
import "source/ui" for Ui
import "source/space" for Space

class GameOverScene is Scene {
  construct new() {
    super()
  }

  setup() {
    _progress = Progress.open()
    _score = params.containsKey("score") ? params["score"] : 0
    _fx = Fx.new()
    _choice = 0
    _clock = 0
    Space.menuCamera()
  }

  world() { Space.world }

  update(dt) {
    _clock = _clock + dt
    _fx.scroll = 0.3
    _fx.update(dt)
    if (_clock > 0.8) {
      _choice = Space.toggled(_choice)
      if (Input.pressed(0, Button.b)) {
        Scene.goTo("scene/hangar/launch.wren:LaunchScene")
      } else if (Input.pressed(0, Button.a)) {
        if (_choice == 0) {
          Scene.goTo("scene/gameplay.wren:GameplayScene")
        } else {
          Scene.goTo("scene/hangar/launch.wren:LaunchScene")
        }
      }
    }
  }

  draw() {
    _fx.anchor = 0
    _fx.drawBackground()
    _fx.drawParticles()
    var fresh = _score > 0 && _score >= _progress.best
    Ui.block(-3.6, 2.2, 0, Vec3.new(0.5, 0.5, 0.2), Hangar.gold)
    Ui.number(_score, 0, 2.6, 0.3, Vec4.white)
    Ui.number(_progress.credits, 0, -0.4, 0.14, Hangar.gold)
    Ui.block(-1.7, -0.7, 0, Vec3.new(0.3, 0.3, 0.15), Hangar.gold)
    Ui.number(_progress.best, 0, -1.9, 0.12, fresh ? Hangar.green : Vec4.new(0.6, 0.62, 0.7, 1))
    if (fresh) {
      for (i in -2..2) Ui.block(i * 0.55, -2.9 + (i.abs == 1 ? 0.15 : 0) * Space.pulse(_clock), 0, Vec3.new(0.25, 0.25, 0.15), Hangar.gold)
    }
    if (_clock > 0.8) Space.choice(-4.2, _choice, _clock)
    Draw.vignette(0.6)
  }

  save() { [_fx.save(), _clock, _choice, _score] }

  load(state) {
    _progress = Progress.open()
    _fx.load(state[0])
    _clock = state[1]
    _choice = state[2]
    _score = state[3]
    Space.menuCamera()
  }
}
