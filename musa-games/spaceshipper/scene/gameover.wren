import "source/space" for MenuScene
import "source/sfx" for Sfx
import "source/ui" for Ui

class GameOverScene is MenuScene {
  construct new() {
    super()
  }

  track { "over" }

  update(dt) {
    super.update(dt)
    if (clock < 0.8) return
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
    var score = params["score"] || 0
    Ui.center("RUN OVER", 150, 64, Ui.red)
    Ui.center("SCORE %(score)    WAVE %(params["wave"] || 1)", 260, 32, Ui.white)
    Ui.center("+%(params["earned"] || 0) CREDITS", 320, 30, Ui.cyan)
    Ui.center("BANK %(progress.credits)", 370, 24, Ui.dim)
    if (score > 0 && score >= progress.best) Ui.center("NEW BEST!", 430, 30, Ui.green)
    Ui.center("A  PLAY AGAIN", 540, 34, Ui.yellow)
    Ui.center("START  HANGAR", 590, 26, Ui.cyan)
  }
}
