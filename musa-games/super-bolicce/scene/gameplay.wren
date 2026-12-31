import "config/settings" for Settings
import "config/tuning" for Tuning
import "logic/table" for Table
import "logic/match" for Match, Turn
import "logic/bars" for Bars
import "models/models" for Models
import "models/venue" for Venue
import "audio/bolicce" for BolicceAudio
import "audio/music" for Music
import "audio/bank" for Bank
import "scene/hud" for Hud
import "scene/ui" for Ui
import "logic/score" for Score
import "logic/teams" for Teams
import "logic/stakes" for Stakes
import "logic/split" for Split
import "logic/prompt" for Prompt
import "models/glow" for Glow
import "config/dimensions" for Dimensions

class GameplayScene is Scene {
  construct new() {
    super()
  }

  setup() {
    Settings.apply()
    Music.start()
    if (!Models.ready || Models.high != Settings.high) Models.load(Settings.high)
    _table = Table.new()
    _match = Match.new(_table, params.containsKey("players") ? params["players"] : 1, params.containsKey("teams") ? params["teams"] : 0)
    _ports = Multiplayer.online ? Math.clamp(Multiplayer.playerCount, 1, Tuning.ports) : Math.min(_match.players, Tuning.ports)
    _paused = false
    _focus = 0
    _choice = Prompt.go
    _dropped = false
    _pitted = false
    _shown = null
    _tick = 0
    _clock = 0
    _suspense = null
    _board = {"stake": "", "last": false, "streak": 0, "broken": false}
    _streak = 0
    _streakKey = null
    _aimShot = [Vec3.new(0, 1.75, -5.8), Vec3.new(0, -0.35, 10.5)]
    _deckShot = [Vec3.new(0, 1.95, 15.5), Vec3.new(0, 0.95, 19.8)]
    light_(_table.world)
    _still = World.new()
    light_(_still)
    _table.world.on("collision") {|a, b, contact| hit_(a, b, contact) }
    Camera.clearTarget()
    Camera.fov = Tuning.aimFov
    var shot = view_()
    Camera.position = shot[0]
    Camera.lookAt(shot[1])
  }

  light_(world) { Venue.light(world) }

  world() { _paused ? _still : _table.world }

  leave() { BolicceAudio.quiet() }

  any_(button) {
    for (i in 0..._ports) {
      if (Input.pressed(i, button)) return true
    }
    return false
  }

  turn_(button) {
    var port = _match.player % _ports
    if (Multiplayer.online) return Input.pressed(port, button)
    return Input.pressed(0, button) || Input.pressed(port, button)
  }

  update(dt) {
    Music.paused(_paused)
    Music.tick(_match)
    if (_paused) {
      pause_()
      return
    }
    _clock = _clock + 1
    if (_match.state == Turn.over) {
      over_(dt)
      return
    }
    var pausing = any_(Button.start)
    var accept = !pausing && turn_(Button.a)
    var back = !pausing && turn_(Button.b)
    if (!_match.prompting) {
      _choice = Prompt.go
    } else if (!pausing) {
      accept = prompt_(accept, back)
      if (accept == null) return
    }
    for (event in _match.update(accept, back, dt)) play_(event)
    if (pausing) {
      _paused = true
      _focus = 0
      BolicceAudio.confirm()
      BolicceAudio.quiet()
      return
    }
    var ball = _table.ball
    var p = ball.position
    var rolling = _match.state == Turn.rolling && _match.gutter == 0 && p.y < 0.13 && p.z < Dimensions.laneEnd
    BolicceAudio.update(rolling ? ball.velocity.length : 0)
    if (_match.state == Turn.rolling && !_pitted && p.z > Dimensions.laneEnd && p.y < -0.05) {
      BolicceAudio.pit(-p.x)
      _pitted = true
    }
    if (_match.aiming) BolicceAudio.bar(Bars.unit(_match.step, _match.current))
    follow_()
  }

  leaveToTitle_() { Scene.goTo("scene/title.wren:TitleScene", {"players": _match.players, "teams": _match.teams}) }

  pause_() {
    BolicceAudio.quiet()
    _focus = Ui.move(_focus, 2, (any_(Button.down) ? 1 : 0) - (any_(Button.up) ? 1 : 0))
    if (any_(Button.b) || any_(Button.start)) {
      BolicceAudio.cancel()
      _paused = false
    } else if (any_(Button.a)) {
      BolicceAudio.confirm()
      if (_focus == 0) {
        _paused = false
      } else {
        leaveToTitle_()
      }
    }
  }

  prompt_(accept, back) {
    var step = Prompt.step(_choice, turn_(Button.left), turn_(Button.right), accept, back)
    if (step[0] != _choice && step[1] == null) Bank.tick.play(100, 0, 1)
    _choice = step[0]
    if (step[1] == "ask") BolicceAudio.confirm()
    if (step[1] == "cancel") BolicceAudio.cancel()
    if (step[1] != "leave") return step[1] == "advance"
    BolicceAudio.confirm()
    leaveToTitle_()
    return null
  }

  over_(dt) {
    BolicceAudio.update(0)
    var accept = turn_(Button.a)
    var celebrating = _match.celebrating
    _match.update(accept, false, dt)
    if (celebrating || !_match.finished) {
      follow_()
      return
    }
    var step = (turn_(Button.right) || turn_(Button.down) ? 1 : 0) - (turn_(Button.left) || turn_(Button.up) ? 1 : 0)
    _focus = Ui.move(_focus, 2, step)
    if (accept) {
      BolicceAudio.confirm()
      if (_focus == 0) {
        _match.restart()
        BolicceAudio.machine()
      } else {
        leaveToTitle_()
      }
    }
    follow_()
  }

  play_(event) {
    if (event == "confirm") {
      BolicceAudio.confirm()
    } else if (event == "cancel") {
      BolicceAudio.cancel()
    } else if (event == "launch") {
      _dropped = false
      _pitted = false
      BolicceAudio.ballDrop(2)
    } else if (event == "gutter") {
      BolicceAudio.gutter(-_table.ball.position.x)
    } else if (event == "miss") {
      BolicceAudio.strike()
    } else if (event == "over") {
      _focus = 0
    } else if (event == "rack") {
      BolicceAudio.machine()
    }
  }

  hit_(a, b, contact) {
    var first = _table.kind(a)
    var second = _table.kind(b)
    var one = a
    var two = b
    if (first != "pin" && (first != "ball" || second == "pin")) {
      var swap = first
      first = second
      second = swap
      one = b
      two = a
    }
    var pan = -contact.position.x
    if (first == "pin" && (second == "pin" || second == "ball")) {
      BolicceAudio.pinHit(contact.speed, pan, one.id, second == "pin" ? two.id : null)
    } else if (first == "ball" && second == "pit") {
      if (!_pitted) BolicceAudio.pit(pan)
      _pitted = true
    } else if (first == "ball" && second == "floor") {
      if (!_dropped) BolicceAudio.ballDrop(contact.speed)
      _dropped = true
    } else if (first == "pin") {
      BolicceAudio.woodHit(contact.speed, pan, one.id)
    }
  }

  view_() {
    var p = _table.ball.position
    var state = _match.state
    if (state == Turn.rolling) {
      var k = Math.clamp((p.z - 12) / 4, 0, 1)
      return [Vec3.new(p.x * 0.5, 1.0 + 0.15 * k, Math.min(p.z - 2.5, 14.8)), Vec3.new(p.x * 0.5, 0.15 + 0.6 * k, Math.min(p.z + 5, 18.8))]
    }
    if (state == Turn.settling && _suspense != null) return [Vec3.new(_suspense.x * 0.5, 1.35, _suspense.z - 1.7), _suspense]
    if (state == Turn.settling || state == Turn.scoring || state == Turn.over) return _deckShot
    return _aimShot
  }

  follow_() {
    if (_match.state != Turn.settling) {
      _suspense = null
    } else if (_suspense == null) {
      _suspense = _match.lastPin
    }
    var shot = view_()
    var aiming = _match.aiming || _match.state == Turn.prepare
    var fov = aiming ? Tuning.aimFov : Tuning.fov
    if (_match.aiming) {
      Camera.fov = fov
      Camera.position = shot[0]
      Camera.lookAt(shot[1])
      return
    }
    var rate = aiming ? 0.2 : (_suspense == null ? 0.1 : 0.04)
    Camera.fov = Camera.fov + (fov - Camera.fov) * rate
    var now = Camera.state
    Camera.position = Vec3.new(now[0], now[1], now[2]).lerp(shot[0], rate)
    Camera.lookAt(Vec3.new(now[3], now[4], now[5]).lerp(shot[1], rate))
  }

  diagram_() {
    var state = _match.state
    if (state == Turn.over) return null
    var mask = _match.pinMask
    if (state == Turn.scoring) {
      if (_match.result == "spare") return _match.split == null ? null : Split.mask(_match.split)
      if (_match.result == "strike") return null
      return Split.count(mask) == 1 || (_match.split != null && _match.fresh) ? mask : null
    }
    if (_match.fresh && !(state == Turn.settling && Split.count(mask) == 1)) return null
    var off = (_clock / Tuning.blinkTicks).floor % 2 == 1
    return off ? mask & (1023 - _match.movingMask) : mask
  }

  draw() {
    Models.scenery()
    var side = Teams.of(_match.player, _match.teams)
    Models.deck(_table.pins, _match.aiming || _match.state == Turn.prepare)
    for (i in 0..._table.pins.count) {
      var pin = _table.pins[i]
      if (pin.mask != 0) Models.pin(pin.position, pin.rotation, i)
    }
    var ball = _table.ball
    if (ball.mask != 0) Models.ball(ball.position, ball.rotation, side)
    var shown = _match.state == Turn.scoring ? _match.result : (_match.state == Turn.over ? "over" : null)
    _tick = _match.state == Turn.scoring || _match.state == Turn.over ? _match.partyTick : 0
    _shown = shown
    _board["rolls"] = _match.allRolls
    _board["teams"] = _match.teams
    _board["focus"] = _match.finished && !_match.celebrating ? _focus : -1
    _board["gutter"] = _match.gutter != 0
    _board["frame"] = (_clock / Tuning.screenTicks).floor
    _board["celebrating"] = _match.celebrating
    _board["split"] = _match.split
    _board["party"] = _match.partyTicks
    _board["fresh"] = _match.fresh
    var asking = _match.prompting && !_paused
    var following = asking ? _match.upcoming : null
    _board["choice"] = asking ? _choice : null
    _board["next"] = following == null || following == _match.player ? null : Teams.tag(following, _match.teams)
    var waiting = _match.waiting
    var key = (Score.signature(_match.allRolls) * 8 + _match.player) * 16 + _match.state
    if (key != _streakKey && !waiting) {
      _streakKey = key
      var list = _match.rolls(_match.player)
      _streak = Score.streak(list)
      var stake = Stakes.line(_match.allRolls, _match.teams, _match.player)
      if (_match.split != null && _match.state != Turn.scoring) stake = stake == "" ? "SPLIT" : "SPLIT  ·  " + stake
      _board["stake"] = stake
      _board["last"] = Stakes.last(list)
      _board["streak"] = _streak
      _board["broken"] = Stakes.broken(list)
    }
    Glow.streak = _streak
    var lit = diagram_()
    _board["pins"] = lit
    Models.screen(shown, _tick, _match.player, _board)
    Models.glow(Game.time, !waiting && (shown == "strike" || shown == "spare" || _match.celebrating))
    if (!_paused && _match.state != Turn.scoring && _match.state != Turn.settling && _match.state != Turn.over) {
      Hud.draw(_match, Multiplayer.online && Multiplayer.playerId != _match.player % _ports, _ports)
    }
    if (!_paused && _suspense != null && lit != null) Hud.pins(lit)
    if (_paused) Hud.pause(_focus)
    Ui.veil(_clock)
  }

  save() { [_paused, _match.save(), _dropped, _pitted, _focus, _ports, _clock, _choice] }

  load(state) {
    _paused = state[0]
    _match.load(state[1])
    _dropped = state[2]
    _pitted = state[3]
    _focus = state[4]
    _ports = state[5]
    _clock = state[6]
    _choice = state[7]
  }
}
