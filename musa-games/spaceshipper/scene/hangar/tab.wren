import "source/progress" for Progress
import "source/hangar" for Hangar
import "source/catalog" for Catalog
import "source/fx" for Fx
import "source/space" for Space

class HangarScene is Scene {
  construct new() {
    super()
  }

  setup() {
    _tab = tab
    _progress = Progress.open()
    _hangar = Hangar.new(_tab, _progress)
    _fx = Fx.new()
    Space.menuCamera()
  }

  world() { Space.world }

  visit_(index) {
    var next = (index + Hangar.tabCount) % Hangar.tabCount
    if (next < Catalog.slotCount) {
      Scene.goTo("scene/hangar/parts.wren:PartsScene", {"slot": next})
    } else if (next == Hangar.upgradesTab) {
      Scene.goTo("scene/hangar/upgrades.wren:UpgradesScene")
    } else {
      Scene.goTo("scene/hangar/launch.wren:LaunchScene")
    }
  }

  update(dt) {
    _fx.scroll = 0.3
    _fx.update(dt)
    var action = _hangar.update(dt, _progress)
    if (action == Hangar.launch) {
      Scene.goTo("scene/gameplay.wren:GameplayScene")
    } else if (action == Hangar.back) {
      Scene.goTo("scene/title.wren:TitleScene")
    } else if (action == Hangar.previous) {
      visit_(_tab - 1)
    } else if (action == Hangar.next) {
      visit_(_tab + 1)
    }
  }

  draw() {
    _fx.anchor = 0
    _fx.drawBackground()
    _hangar.draw(_progress)
    Draw.vignette(0.6)
  }

  save() { [_tab, _hangar.save(), _fx.save()] }

  load(state) {
    _tab = state[0]
    _progress = Progress.open()
    _hangar = Hangar.new(_tab, _progress)
    _hangar.load(state[1])
    _fx.load(state[2])
    Space.menuCamera()
  }
}
