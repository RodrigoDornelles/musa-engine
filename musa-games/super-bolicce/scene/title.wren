import "config/settings" for Settings
import "config/tuning" for Tuning
import "audio/bolicce" for BolicceAudio
import "audio/music" for Music
import "logic/teams" for Teams
import "models/venue" for Venue
import "models/models" for Models
import "scene/ui" for Ui
import "scene/flight" for Flight
import "models/glow" for Glow
import "config/palette" for Palette

class TitleScene is Scene {
  construct new() {
    super()
  }

  setup() {
    _players = params.containsKey("players") ? params["players"] : 1
    _teams = params.containsKey("teams") ? params["teams"] : 0
    _focus = 0
    _clock = 0
    Settings.apply()
    _look = World.new()
    Venue.light(_look)
    Camera.clearTarget()
    var position = Vec3.new(0, 1.7, 16.2)
    var target = Vec3.new(0, 1.6, 19.8)
    _flown = params.containsKey("flight")
    if (_flown) {
      _flight = Flight.new(position, target, Tuning.fov)
    } else {
      Camera.fov = Tuning.fov
      Camera.position = position
      Camera.lookAt(target)
    }
    if (Multiplayer.online) {
      _players = Math.clamp(Multiplayer.playerCount, 1, Tuning.players)
      if (!Teams.allowed(_teams).contains(_players)) _teams = 0
    }
  }

  world() { _look }

  any_(button) { Input.pressed(0, button) }

  change_(move) {
    if (_focus == 1) {
      var at = Teams.modes.indexOf(_teams)
      _teams = Teams.modes[(at + move + Teams.modes.count) % Teams.modes.count]
      _players = Teams.fit(_teams, _players)
    } else if (_focus == 2) {
      _players = Teams.step(_teams, _players, move)
    } else if (_focus == 3) {
      Settings.toggle()
    } else {
      return false
    }
    return true
  }

  update(dt) {
    _clock = _clock + 1
    BolicceAudio.update(0)
    Music.menu()
    Music.tick()
    if (_flight != null) {
      _flight.step()
      if (_flight.done) _flight = null
      return
    }
    _focus = Ui.move(_focus, 4, (any_(Button.down) ? 1 : 0) - (any_(Button.up) ? 1 : 0))
    var side = (any_(Button.right) ? 1 : 0) - (any_(Button.left) ? 1 : 0)
    if (side != 0 && change_(side)) BolicceAudio.confirm()
    if (any_(Button.b) && _focus != 0) {
      _focus = 0
      BolicceAudio.cancel()
    }
    if (any_(Button.a)) {
      if (_focus == 0) {
        BolicceAudio.confirm()
        Scene.goTo("scene/gameplay.wren:GameplayScene", {"players": _players, "teams": _teams})
      } else if (change_(1)) {
        BolicceAudio.confirm()
      }
    }
  }

  draw() {
    Palette.current = 0
    if (!Models.ready || Models.high != Settings.high) Models.load(Settings.high)
    Glow.beat = Music.swell
    Glow.swell = Music.pulse
    Glow.count = Music.mark
    Glow.strong = Music.strong
    Models.scenery()
    if (_menu == null) _menu = {}
    _menu["focus"] = _focus
    _menu["teams"] = _teams
    _menu["players"] = _players
    _menu["quality"] = Settings.label
    _menu["frame"] = (_clock / Tuning.screenTicks).floor
    Models.screen(null, 0, null, _menu)
    Glow.streak = 0
    Models.glow(Game.time, false)
    Ui.rect(0.2, 0.888, 0.6, 0.062, Ui.panel)
    Ui.hint("Direcional escolhe     A confirma     B volta")
    if (!_flown) Ui.veil(_clock)
  }

  save() { [_players, _teams, _focus, Settings.high, _clock] }

  load(state) {
    _players = state[0]
    _teams = state[1]
    _focus = state[2]
    Settings.restore(state[3])
    _clock = state[4]
  }
}
