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
import "config/palette" for Palette
import "config/dimensions" for Dimensions
import "config/lang" for Lang
import "scene/pointer" for Pointer
import "scene/menu" for Menu
import "scene/net" for Net
import "scene/flight" for Flight
import "config/style" for Style
import "models/tv" for Tv

class GameplayScene is Scene {
  construct new() {
    super()
  }

  setup() {
    Lang.load()
    Settings.apply()
    Music.start()
    Models.sync()
    _table = Table.new()
    _match = Match.new(_table, params.containsKey("players") ? params["players"] : 1, params.containsKey("teams") ? params["teams"] : 0)
    _seats = params.containsKey("seats") ? params["seats"] : null
    Teams.numbers = params.containsKey("numbers") ? params["numbers"] : null
    Palette.colors = params.containsKey("colors") ? params["colors"] : null
    _ports = _seats != null ? 1 : Math.min(_match.players, Tuning.ports)
    _leaving = false
    _asking = false
    _cam = null
    _flight = null
    _paused = false
    _focus = 0
    _choice = Prompt.go
    _dropped = false
    _pitted = false
    _shown = null
    _tick = 0
    _clock = 0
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
    var shot = view_()
    Camera.fov = Tuning.aimFov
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

  online { _seats != null }
  remote { online && _seats[_match.player] != Multiplayer.playerId }

  turn_(button) {
    if (online) return !remote && Input.pressed(0, button)
    var port = Teams.number(_match.player) % _ports
    return Input.pressed(0, button) || Input.pressed(port, button)
  }

  update(dt) {
    Music.paused(_paused)
    Music.tick(_match)
    if (_leaving || (online && network_())) return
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
    var far = remote
    _match.remote = far
    if (far) {
      var order = order_()
      accept = order[0]
      back = order[1]
      _choice = Prompt.go
    } else if (!_match.prompting) {
      _choice = Prompt.go
    } else if (!pausing) {
      var pill = Pointer.pill()
      if (pill != null && (Pointer.moved || Pointer.click)) {
        _choice = Prompt.asking(_choice) ? [Prompt.quit, Prompt.stay][pill] : [Prompt.menu, Prompt.go][pill]
        if (Pointer.click) accept = true
      }
      if (Pointer.back) back = true
      accept = prompt_(accept, back)
      if (accept == null) return
    }
    var state = _match.state
    var step = _match.aiming ? _match.step : 0
    var events = _match.update(accept, back, dt)
    for (event in events) play_(event)
    if (online && !far) report_(state, step, events)
    if (pausing) {
      pausing_()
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

  report_(before, step, events) {
    if (before >= Turn.position && before <= Turn.spin) {
      if (events.contains("confirm")) Net.game("a %(step) %(_match.locked(step))")
      if (events.contains("cancel")) Net.game("b")
    } else if (before == Turn.settling && _match.state == Turn.scoring) {
      Net.game("r %(_match.standingMask) %(_match.gutter) %(_match.fieldGoal ? 1 : 0)")
    } else if (before == Turn.scoring && events.contains("confirm")) {
      Net.game("n")
    }
  }

  order_() {
    var message = Net.peek()
    if (message == null || message[1][0] != "g") return [false, false]
    var parts = message[1]
    var type = parts[3]
    var accept = false
    var back = false
    if (type == "a") {
      if (!_match.aiming || _match.step != Num.fromString(parts[4])) return [false, false]
      _match.feed(Num.fromString(parts[5]))
      accept = true
    } else if (type == "b") {
      if (!_match.aiming) return [false, false]
      back = true
    } else if (type == "r") {
      if (_match.state != Turn.rolling && _match.state != Turn.settling) return [false, false]
      _match.verdict = [Num.fromString(parts[4]), Num.fromString(parts[5]), Num.fromString(parts[6])]
    } else if (type == "n") {
      if (!_match.ready) return [false, false]
      accept = true
    }
    Net.drop()
    return [accept, back]
  }

  network_() {
    if (!Multiplayer.online) {
      _leaving = true
      Net.reset()
      Scene.goTo("scene/title.wren:TitleScene", {"flight": true, "note": "Connection lost"})
      return true
    }
    if (Multiplayer.isHost) {
      var clients = Net.clients
      if (!_seats.all {|client| clients.contains(client) }) {
        Net.game("q A player left the match")
        toRoom_("A player left the match")
        return true
      }
    }
    var message = Net.peek()
    while (message != null) {
      var parts = message[1]
      var current = parts[0] == "g" && Num.fromString(parts[1]) == Net.match && Num.fromString(parts[2]) != Multiplayer.playerId
      if (current && parts[3] == "q") {
        Net.drop()
        toRoom_(parts.count > 4 ? parts[4..-1].join(" ") : null)
        return true
      }
      if (current) return false
      Net.drop()
      message = Net.peek()
    }
    return false
  }

  toRoom_(note) {
    _leaving = true
    var out = {"room": true, "flight": true}
    if (note != null) out["note"] = note
    Scene.goTo("scene/title.wren:TitleScene", out)
  }

  giveUp_() {
    if (!online) {
      _leaving = true
      Scene.goTo("scene/title.wren:TitleScene", {"flight": true})
      return
    }
    Net.game("q A player gave up")
    toRoom_("A player gave up")
  }

  leaveToTitle_() {
    _leaving = true
    Scene.goTo("scene/title.wren:TitleScene", {"players": _match.players, "teams": _match.teams, "flight": true})
  }

  pausing_() {
    _paused = true
    _asking = false
    _focus = 0
    _cam = Camera.state
    _flight = Flight.new(Tv.eye, Tv.look, Tuning.fov, 14)
    BolicceAudio.confirm()
    BolicceAudio.quiet()
  }

  resume_() {
    _paused = false
    _flight = null
    Camera.state = _cam
  }

  pauseItems_() {
    if (_asking) return Menu.pair(Menu.item("yes", I18n.t("YES, GIVE UP")), Menu.item("back", I18n.t("NO")), 140)
    return Menu.stack([Menu.item("continue", I18n.t("CONTINUE")), Menu.stepper("graphics", I18n.t("GRAPHICS    {0}", [Settings.label])),
      Menu.stepper("language", I18n.t("LANGUAGE    {0}", [Lang.label])), Menu.item("giveup", I18n.t("GIVE UP"))], 340)
  }

  pause_() {
    BolicceAudio.quiet()
    if (_flight != null) {
      _flight.step()
      if (_flight.done) _flight = null
      return
    }
    if (any_(Button.start)) {
      BolicceAudio.cancel()
      resume_()
      return
    }
    var items = pauseItems_()
    var step = Menu.input(items, _focus, Fn.new {|button| any_(button) })
    _focus = step[0]
    var action = step[1]
    if (action == null) return
    if (action == "back") {
      BolicceAudio.cancel()
      if (_asking) {
        _asking = false
        _focus = 3
      } else {
        resume_()
      }
      return
    }
    BolicceAudio.confirm()
    if (action == "continue") {
      resume_()
    } else if (action == "graphics") {
      Settings.step(step[2])
      light_(_table.world)
      light_(_still)
    } else if (action == "language") {
      Lang.step(step[2])
      _streakKey = null
    } else if (action == "giveup") {
      _asking = true
      _focus = 1
    } else if (action == "yes") {
      giveUp_()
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
    giveUp_()
    return null
  }

  over_(dt) {
    BolicceAudio.update(0)
    var accept = online ? Input.pressed(0, Button.a) : turn_(Button.a)
    var celebrating = _match.celebrating
    _match.update(accept, false, dt)
    if (celebrating || !_match.finished) {
      follow_()
      return
    }
    var pill = Pointer.pill()
    if (online) {
      if (accept || (pill == 1 && Pointer.click)) {
        BolicceAudio.confirm()
        if (Multiplayer.isHost) Net.game("q")
        toRoom_(null)
      }
      follow_()
      return
    }
    var step = (turn_(Button.right) || turn_(Button.down) ? 1 : 0) - (turn_(Button.left) || turn_(Button.up) ? 1 : 0)
    _focus = Ui.move(_focus, 2, step)
    if (pill != null && (Pointer.moved || Pointer.click)) {
      _focus = 1 - pill
      if (Pointer.click) accept = true
    }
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
    if (state == Turn.settling || state == Turn.scoring || state == Turn.over) return _deckShot
    return _aimShot
  }

  follow_() {
    var shot = view_()
    var aiming = _match.aiming || _match.state == Turn.prepare
    var fov = aiming ? Tuning.aimFov : Tuning.fov
    if (_match.aiming) {
      Camera.fov = fov
      Camera.position = shot[0]
      Camera.lookAt(shot[1])
      return
    }
    var rate = aiming ? 0.2 : 0.1
    Camera.fov = Camera.fov + (fov - Camera.fov) * rate
    var now = Camera.state
    Camera.position = Vec3.new(now[0], now[1], now[2]).lerp(shot[0], rate)
    Camera.lookAt(Vec3.new(now[3], now[4], now[5]).lerp(shot[1], rate))
  }

  diagram_() {
    var state = _match.state
    if (state == Turn.over) return null
    var mask = _match.pinMask
    var off = (_clock / Tuning.blinkTicks).floor % 2 == 1
    var shown = off ? mask & (1023 - _match.movingMask) : mask
    if (state == Turn.scoring) {
      if (_match.result == "spare") return _match.split == null ? null : Split.mask(_match.split)
      if (_match.result == "strike") return null
      return _match.result == "miss" ? null : shown
    }
    return shown
  }

  draw() {
    Glow.beat = Music.swell
    Glow.swell = Music.pulse
    Glow.count = Music.mark
    Glow.strong = Music.strong
    Models.sync()
    Models.scenery()
    var side = Teams.of(_match.player, _match.teams)
    Palette.current = _match.state == Turn.over ? 0 : side
    Models.deck(_table.pins, _match.aiming || _match.state == Turn.prepare)
    for (i in 0..._table.pins.count) {
      var pin = _table.pins[i]
      if (pin.mask != 0) Models.pin(pin.position, pin.rotation, i)
    }
    var ball = _table.ball
    if (ball.mask != 0) Models.ball(ball.position, ball.rotation, side, Style.ball)
    var shown = _match.state == Turn.scoring ? _match.result : (_match.state == Turn.over ? "over" : null)
    _tick = _match.state == Turn.scoring || _match.state == Turn.over ? _match.partyTick : 0
    _shown = shown
    _board["rolls"] = _match.allRolls
    _board["teams"] = _match.teams
    _board["focus"] = _match.finished && !_match.celebrating ? _focus : -1
    _board["gutter"] = _match.gutter != 0
    _board["frame"] = (_clock / Settings.screenTicks).floor
    _board["celebrating"] = _match.celebrating
    _board["split"] = _match.split
    _board["leave"] = _match.leave
    _board["opening"] = _match.opening
    _board["fieldGoal"] = _match.fieldGoal
    _board["party"] = _match.partyTicks
    _board["fresh"] = _match.fresh
    _board["pulses"] = Music.pulses
    var asking = _match.prompting && !_paused
    var following = asking ? _match.upcoming : null
    asking = asking && !remote
    _board["online"] = online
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
      _board["streak"] = _streak
      _board["broken"] = Stakes.broken(list)
    }
    Glow.streak = _streak
    var lit = diagram_()
    _board["pins"] = lit
    if (_paused) {
      var items = pauseItems_()
      var title = I18n.t(_asking ? "GIVE UP THE MATCH?" : "PAUSE")
      var view = Menu.view(items, _focus.min(items.count - 1), {"title": title, "status": null, "notes": null, "table": null})
      view["frame"] = 0
      Models.menu(view)
    } else {
      Models.screen(shown, _tick, _match.player, _board)
    }
    Models.glow(Game.time, !waiting && (shown == "strike" || shown == "spare" || _match.celebrating))
    if (!_paused && _match.state != Turn.scoring && _match.state != Turn.settling && _match.state != Turn.over) {
      Hud.draw(_match, remote)
    }
    Ui.veil(_clock)
  }

  save() { [_paused, _match.save(), _dropped, _pitted, _focus, _ports, _clock, _choice, Settings.level, _asking, _cam, Palette.colors, Teams.numbers_] }

  load(state) {
    _paused = state[0]
    _match.load(state[1])
    _dropped = state[2]
    _pitted = state[3]
    _focus = state[4]
    _ports = state[5]
    _clock = state[6]
    _choice = state[7]
    Settings.restore(state[8])
    _asking = state[9]
    Palette.colors = state[11]
    Teams.numbers = state[12]
    _cam = state[10]
    _flight = null
  }
}
