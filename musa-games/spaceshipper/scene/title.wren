import "source/progress" for Progress
import "source/hangar" for Hangar
import "source/fx" for Fx
import "source/ui" for Ui
import "source/space" for Space

class TitleScene is Scene {
  construct new() {
    super()
  }

  setup() {
    _progress = Progress.open()
    _hangar = Hangar.new(Hangar.launchTab, _progress)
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
    _hangar.tick(dt)
    _choice = Space.toggled(_choice)
    if (Input.pressed(0, Button.a)) {
      if (_choice == 0) {
        Scene.goTo("scene/gameplay.wren:GameplayScene")
      } else {
        Scene.goTo("scene/hangar/launch.wren:LaunchScene")
      }
    }
  }

  draw() {
    _fx.anchor = 0
    _fx.drawBackground()
    _hangar.showcase(_progress, 0.8, 1.7)
    _fx.drawParticles()
    Ui.number(_progress.best, 0, -2.6, 0.16, Vec4.new(0.95, 0.97, 1, 1))
    Ui.block(-1.9, -2.0, 0, Vec3.new(0.3, 0.3, 0.15), Hangar.gold)
    Ui.block(1.9, -2.0, 0, Vec3.new(0.3, 0.3, 0.15), Hangar.gold)
    Ui.block(0, -2.0, 0, Vec3.new(0.4, 0.4, 0.15), Hangar.gold)
    Space.choice(-4.2, _choice, _clock)
    Draw.vignette(0.6)
  }

  save() { [_hangar.save(), _fx.save(), _clock, _choice] }

  load(state) {
    _progress = Progress.open()
    _hangar.load(state[0])
    _fx.load(state[1])
    _clock = state[2]
    _choice = state[3]
    Space.menuCamera()
  }
}
