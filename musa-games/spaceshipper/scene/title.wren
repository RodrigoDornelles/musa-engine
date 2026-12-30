import "source/space" for MenuScene
import "source/ship" for ShipMesh
import "source/sfx" for Sfx
import "source/ui" for Ui

class TitleScene is MenuScene {
  construct new() {
    super()
  }

  update(dt) {
    super.update(dt)
    if (Input.pressed(0, Button.a)) {
      Sfx.play("pickup")
      Scene.goTo("scene/gameplay.wren:GameplayScene")
    } else if (Input.pressed(0, Button.start)) {
      Sfx.play("blip")
      Scene.goTo("scene/hangar.wren:HangarScene")
    }
  }

  draw() {
    super.draw()
    ShipMesh.show(progress.loadout, 0, 0, 1.6, clock)
    Ui.center("SG. DANIEL SPACESHIPPER", 80, 56, Ui.white)
    Ui.center("A  PLAY", 540, 34, Ui.yellow)
    Ui.center("START  HANGAR", 590, 26, Ui.cyan)
    Ui.center("STICK steer    A fire    B boost    L brake    START pause", 660, 20, Ui.dim)
    if (progress.best > 0) Ui.center("BEST %(progress.best)", 150, 24, Ui.dim)
  }
}
