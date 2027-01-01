import "config/settings" for Settings
import "config/lang" for Lang
import "audio/bolicce" for BolicceAudio
import "audio/music" for Music
import "models/models" for Models
import "models/tv" for Tv
import "scene/ui" for Ui

class SplashScene is Scene {
  construct new() {
    super()
  }

  setup() {
    if (Musa.deviceName == "dreamcast") {
      Settings.restore(Settings.low)
      Musa.coreOption["musa-frameskip"] = 1
    }
    Lang.load()
    Settings.apply()
    BolicceAudio.ambient(false)
    _steps = [Fn.new { Tv.canvas }, Fn.new { Models.sync() }]
    _step = 0
    _painted = false
  }

  update(dt) {
    if (!_painted) return
    if (_step < _steps.count) {
      _steps[_step].call()
      _step = _step + 1
      _painted = false
    } else if (Scheduler.idle) {
      BolicceAudio.ambient(true)
      Scene.goTo("scene/title.wren:TitleScene")
    }
  }

  draw() {
    Ui.rect(0, 0, 1, 1, Vec4.new(0, 0, 0, 1))
    Musa.drawSplash()
    Ui.rect(0.3, 0.8, 0.4, 0.014, Vec4.new(0.2, 0.2, 0.24, 1))
    Ui.rect(0.3, 0.8, 0.4 * (_step + 1) / (_steps.count + 2), 0.014, Vec4.new(1, 1, 1, 1))
    _painted = true
  }
}
