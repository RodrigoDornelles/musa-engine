import "config/settings" for Settings
import "config/tuning" for Tuning
import "config/lang" for Lang
import "config/style" for Style
import "audio/bolicce" for BolicceAudio
import "audio/music" for Music
import "logic/teams" for Teams
import "logic/room" for Room
import "models/venue" for Venue
import "models/models" for Models
import "models/tv" for Tv
import "scene/ui" for Ui
import "scene/flight" for Flight
import "scene/menu" for Menu
import "scene/net" for Net
import "models/glow" for Glow
import "config/palette" for Palette

class TitleScene is Scene {
  construct new() {
    super()
  }

  setup() {
    Lang.load()
    _players = params.containsKey("players") ? params["players"] : 1
    _teams = params.containsKey("teams") ? params["teams"] : 0
    _clock = 0
    _tick = 0
    _note = params.containsKey("note") ? params["note"] : null
    _rooms = false
    _screen = "root"
    _pick = null
    Teams.numbers = null
    Palette.colors = null
    if (!params.containsKey("players") && Net.local.count > 0) {
      _players = Net.local.count
      _teams = Net.local.teams
    }
    _focus = 0
    if (params.containsKey("players")) {
      if (_teams > 0 || _players > 1) {
        open_("local", "start")
      } else {
        open_("play", "solo")
      }
    }
    Settings.apply()
    _look = World.new()
    Venue.light(_look)
    Camera.clearTarget()
    _flown = params.containsKey("flight")
    if (_flown) {
      _flight = Flight.new(Tv.eye, Tv.look, Tuning.fov)
    } else {
      Camera.fov = Tuning.fov
      Camera.position = Tv.eye
      Camera.lookAt(Tv.look)
    }
    if (params.containsKey("room") && Multiplayer.online) {
      if (Multiplayer.isHost) Net.room.unready()
      lobby_()
    }
    watch_()
  }

  world() { _look }

  any_(button) { Input.pressed(0, button) }

  items_() {
    var back = Menu.item("back", I18n.t("BACK"))
    if (_screen == "root") {
      var credits = Menu.item("credits", I18n.t("CREDITS"))
      credits[3] = true
      return Menu.stack([Menu.item("roll", I18n.t("LET'S ROLL!")), Menu.item("options", I18n.t("OPTIONS")), credits, Menu.item("exit", I18n.t("EXIT"))], 260)
    }
    if (_screen == "play") {
      return Menu.stack([Menu.item("solo", I18n.t("SOLO MATCH")), Menu.item("multiplayer", I18n.t("MULTIPLAYER")), Menu.item("custom", I18n.t("CUSTOMIZE")), back], 260)
    }
    if (_screen == "multiplayer") return Menu.stack([Menu.item("online", I18n.t("ONLINE")), Menu.item("local", I18n.t("LOCAL")), back], 260)
    if (_screen == "online") {
      var create = Menu.item("create", I18n.t("CREATE ROOM"))
      var find = Menu.item("find", I18n.t("SEARCH ROOM"))
      create[3] = !_rooms
      find[3] = !_rooms
      return Menu.stack([create, find, back], 300)
    }
    if (_screen == "local") return local_items_(back)
    if (_screen == "exit") return Menu.pair(Menu.item("quit", I18n.t("YES, EXIT")), Menu.item("back", I18n.t("NO")), 200)
    if (_screen == "browse") return browse_(back)
    if (_screen == "lobby") return lobby_items_()
    if (_screen == "custom") return Menu.stack([Menu.stepper("pins", Style.pinName), Menu.stepper("ball", I18n.t("BALL    {0}", [Style.ballName])), back], 260)
    return Menu.stack([Menu.stepper("graphics", I18n.t("GRAPHICS    {0}", [Settings.label])), Menu.stepper("language", I18n.t("LANGUAGE    {0}", [Lang.label])), back], 340)
  }

  local_items_(back) {
    var players = Menu.stepper("players", I18n.t("PLAYERS    {0}", [_players]))
    var mode = Menu.stepper("split", Teams.label(_teams))
    var start = Menu.item("start", I18n.t("START"))
    start[3] = !Net.local.balanced
    return room_items_(Net.local, [players, mode, pick_item_(Net.local), start, back])
  }

  pick_item_(room) {
    var label = _pick != null ? "CANCEL" : (room.teams == 0 ? "SWAP COLORS" : "SWAP TEAMS")
    var item = Menu.item("pick", I18n.t(label))
    item[3] = room.count < 2
    return item
  }

  room_items_(room, out) {
    for (i in 0...out.count) {
      out[i][4] = [8, 52 + i * 34, 232, 28]
      if (_pick != null && out[i][0] != "pick") out[i][3] = true
    }
    if (_pick != null) {
      for (seat in seats_(room)) {
        var item = Menu.item("seat%(room.members[seat[0]][0])", null)
        item[4] = seat[1]
        out.add(item)
      }
    }
    return out
  }

  seats_(room) {
    var out = []
    var y = 50
    if (room.teams == 0) {
      for (i in 0...room.count) out.add([i, [262, y + i * 26, 244, 23]])
      return out
    }
    var row = room.teams == 2 ? 22 : 19
    for (team in 0...room.teams) {
      y = y + 19
      for (i in 0...room.count) {
        if (room.members[i][1] != team) continue
        out.add([i, [262, y, 244, row - 2]])
        y = y + row
      }
      y = y + 5
    }
    return out
  }

  current_room_ { _screen == "lobby" ? Net.room : Net.local }

  table_() {
    if (_screen != "local" && (_screen != "lobby" || !Multiplayer.online)) return null
    var lobby = _screen == "lobby"
    var room = current_room_
    if (room.count == 0) return null
    var items = items_()
    var at = items[_focus.min(items.count - 1)][0]
    var heads = []
    var cells = []
    var team = -1
    for (seat in seats_(room)) {
      var index = seat[0]
      var member = room.members[index]
      var rect = seat[1]
      if (room.teams > 0 && member[1] != team) {
        team = member[1]
        heads.add([I18n.t("TEAM {0}", [Teams.name(team)]), team, [rect[0], rect[1] - 19, rect[2], 19]])
      }
      var name = I18n.t("CONTROLLER {0}", [index + 1])
      var mark = ""
      var lit = false
      if (lobby) {
        name = member[0] == Multiplayer.playerId ? I18n.t("YOU") : ""
        mark = member[0] == 0 ? I18n.t("HOST") : (member[2] ? I18n.t("READY") : "-")
        lit = member[2]
      }
      var picked = _pick == member[0]
      if (picked) mark = I18n.t("PICKED")
      cells.add([I18n.t("P{0}", [index + 1]), member[1], name, mark, at == "seat%(member[0])", lit, rect, picked])
    }
    return [heads, cells]
  }

  hint_() {
    var items = items_()
    var id = items[_focus.min(items.count - 1)][0]
    var room = current_room_
    var colors = room.teams == 0
    if (id == "split" || id == "mode") return I18n.t("A: next mode")
    if (id == "players") return I18n.t(_teams == 3 ? "3 teams play with 6" : "A: next player count")
    var keep = colors ? "A: keep the colors" : "A: keep the teams"
    if (id == "pick") return I18n.t(_pick != null ? keep : (colors ? "A: choose two players to trade colors" : "A: choose two players to trade teams"))
    if (id.startsWith("seat")) {
      if (_pick == -1) return I18n.t("A: pick the first player")
      if (id == "seat%(_pick)") return I18n.t(keep)
      var first = room.find(_pick)
      var second = room.find(Num.fromString(id[4..-1]))
      return I18n.t(first != null && second != null && first[1] != second[1] ? "A: trade the two" : "A: pick this one instead")
    }
    if (id == "ready") {
      var me = Net.room.find(Multiplayer.playerId)
      return I18n.t(me != null && me[2] ? "A: not ready yet" : "A: I am ready")
    }
    if (id == "start") return I18n.t("A: start the match")
    return I18n.t(_screen == "lobby" && _rooms ? "A: leave the room" : "A: go back")
  }

  focus_(id) {
    var items = items_()
    for (i in 0...items.count) {
      if (items[i][0] == id) _focus = i
    }
  }

  seat_pick_(client) {
    if (_pick == -1) {
      _pick = client
      return
    }
    if (_pick != client && !current_room_.exchange(_pick, client)) {
      _pick = client
      return
    }
    _pick = null
    if (_screen == "lobby") share_()
    focus_("pick")
  }

  toggle_pick_() {
    if (_pick != null) {
      _pick = null
      focus_("pick")
      return
    }
    _pick = -1
    var room = current_room_
    focus_("seat%(room.members[seats_(room)[0][0]][0])")
  }

  seat_() {
    var room = Net.local
    if (room.count == _players && room.teams == _teams) return
    room.sync([])
    room.teams = _teams
    room.sync((0..._players).toList)
    room.teams = _teams
  }

  browse_(back) {
    var out = []
    var list = Multiplayer.rooms
    for (i in 0...list.count.min(4)) {
      var room = list[i]
      var item = Menu.item("join%(i)", "%(room["name"])  ·  %(room["region"])  ·  %(room["players"])/%(room["capacity"])")
      item[3] = !room["joinable"]
      item[4] = [60, 82 + i * 32, 392, 28]
      out.add(item)
    }
    out.addAll(Menu.row([Menu.item("refresh", I18n.t("REFRESH")), back], 220, 28))
    return out
  }

  lobby_items_() {
    var room = Net.room
    var out = []
    var me = Multiplayer.online ? room.find(Multiplayer.playerId) : null
    if (me != null) {
      var players = Menu.item("count", I18n.t("PLAYERS    {0}", [room.count]))
      players[3] = true
      out.add(players)
      if (Multiplayer.isHost) {
        var mode = Menu.stepper("mode", Teams.label(room.teams))
        mode[3] = Room.modesFor(room.count).count < 2 && room.teams == 0
        var start = Menu.item("start", I18n.t("START"))
        start[3] = !room.canStart
        out.addAll([mode, pick_item_(room), start])
      } else {
        var mode = Menu.item("mode", Teams.label(room.teams))
        mode[3] = true
        out.add(mode)
        out.add(Menu.item("ready", I18n.t(me[2] ? "NOT READY" : "READY")))
      }
    }
    out.add(Menu.item("back", I18n.t(_rooms ? "LEAVE" : "BACK")))
    return room_items_(room, out)
  }

  open_(screen, id) {
    _screen = screen
    _pick = null
    _focus = screen == "exit" ? 1 : 0
    _note = null
    if (screen == "local") {
      _players = Teams.fit(_teams, _players.max(2))
      seat_()
    }
    if (id == null) return
    var items = items_()
    for (i in 0...items.count) {
      if (items[i][0] == id) _focus = i
    }
  }

  probe_() {
    Multiplayer.refresh()
    _rooms = Multiplayer.listing_ == 1 || Multiplayer.listing_ == 2
  }

  lobby_() {
    probe_()
    var note = _note
    open_("lobby", Multiplayer.online && Net.room.find(Multiplayer.playerId) != null ? "ready" : null)
    _note = note
  }

  watch_() {
    if (Multiplayer.online && _screen != "lobby") {
      Net.reset()
      lobby_()
    } else if (_screen == "lobby" && Multiplayer.state == "offline") {
      Net.reset()
      open_("online", null)
      probe_()
      _note = "Connection lost"
    }
  }

  back_() {
    if (_pick != null) {
      toggle_pick_()
    } else if (_screen == "root") {
      if (_focus == 0) return
      _focus = 0
    } else if (_screen == "play") {
      open_("root", "roll")
    } else if (_screen == "multiplayer") {
      open_("play", "multiplayer")
    } else if (_screen == "local") {
      open_("multiplayer", "local")
    } else if (_screen == "online") {
      Multiplayer.leave()
      open_("multiplayer", "online")
    } else if (_screen == "browse") {
      open_("online", "find")
    } else if (_screen == "lobby") {
      if (!_rooms) {
        _note = "Leave from the RetroArch Netplay menu"
      } else {
        Multiplayer.leave()
        Net.reset()
        open_("online", "create")
      }
    } else if (_screen == "custom") {
      open_("play", "custom")
    } else {
      open_("root", _screen)
    }
    BolicceAudio.cancel()
  }

  cycle_(list, value, move) { list[(list.indexOf(value) + move + list.count) % list.count] }

  step_(id, move) {
    if (id == "players") {
      _players = cycle_(Teams.allowed(_teams).where {|n| n > 1 }.toList, _players, move)
      seat_()
    } else if (id == "split") {
      _teams = cycle_(Teams.modes, _teams, move)
      _players = Teams.fit(_teams, _players.max(2))
      seat_()
    } else if (id == "mode") {
      var modes = Room.modesFor(Net.room.count)
      Net.room.teams = modes.contains(Net.room.teams) ? cycle_(modes, Net.room.teams, move) : 0
      share_()
    } else if (id == "pins") {
      Style.pins = Style.pins + move
    } else if (id == "ball") {
      Style.ball = Style.ball + move
    } else if (id == "graphics") {
      Settings.step(move)
      Venue.light(_look)
    } else if (id == "language") {
      Lang.step(move)
    }
    BolicceAudio.confirm()
  }

  play_(players, teams) { play_(players, teams, null, null) }

  play_(players, teams, numbers, colors) {
    var map = {"players": players, "teams": teams}
    if (numbers != null) map["numbers"] = numbers
    if (colors != null) map["colors"] = colors
    _leaving = true
    Scene.goTo("scene/gameplay.wren:GameplayScene", map)
  }

  share_() { Multiplayer.send("room " + Net.room.encode()) }

  request_(what) {
    if (!Multiplayer.isHost) {
      Multiplayer.send("req " + what)
      return
    }
    if (what == "ready") Net.room.toggle(0)
    share_()
  }

  choose_(item, move) {
    var id = item[0]
    if (item[3]) {
      BolicceAudio.cancel()
      return
    }
    if (item[2]) {
      step_(id, move)
      return
    }
    if (id == "back") {
      back_()
      return
    }
    BolicceAudio.confirm()
    if (id == "roll") {
      open_("play", null)
    } else if (id == "exit" || id == "custom" || id == "options" || id == "local") {
      open_(id, null)
    } else if (id == "multiplayer") {
      open_("multiplayer", null)
    } else if (id == "online") {
      Multiplayer.leave()
      probe_()
      open_("online", _rooms ? "create" : "back")
    } else if (id == "quit") {
      Engine.quit()
    } else if (id == "solo") {
      play_(1, 0)
    } else if (id == "create") {
      Net.reset()
      Multiplayer.createRoom("Strikewave", Room.seats)
      if (Multiplayer.state == "offline") {
        _note = "Could not create the room"
      } else {
        open_("lobby", null)
      }
    } else if (id == "find") {
      Multiplayer.refresh()
      open_("browse", null)
    } else if (id == "refresh") {
      Multiplayer.refresh()
    } else if (id.startsWith("join")) {
      Net.reset()
      Multiplayer.joinRoom(Num.fromString(id[4..-1]))
      if (Multiplayer.state == "offline" || Multiplayer.state == "browsing") {
        _note = "Could not join the room"
      } else {
        open_("lobby", null)
      }
    } else if (id == "ready") {
      request_(id)
    } else if (id == "pick") {
      toggle_pick_()
    } else if (id.startsWith("seat")) {
      seat_pick_(Num.fromString(id[4..-1]))
    } else if (id == "start") {
      if (_screen == "lobby") {
        start_()
      } else {
        var room = Net.local
        play_(room.count, room.teams, room.numbers(room.order), room.colors(room.order))
      }
    }
  }

  start_() {
    var room = Net.room
    Net.match = Net.match + 1
    var list = room.order.map {|m| "%(m[0]):%(room.members.indexOf(m)):%(m[1])" }.join(",")
    Multiplayer.send("start %(Net.match) %(room.teams) %(list)")
    enter_(room.teams, list)
  }

  enter_(teams, list) {
    var seats = []
    var numbers = []
    var colors = []
    for (entry in list.split(",")) {
      var part = entry.split(":")
      seats.add(Num.fromString(part[0]))
      numbers.add(Num.fromString(part[1]))
      colors.add(Num.fromString(part[2]))
    }
    _leaving = true
    var map = {"players": seats.count, "teams": teams, "seats": seats, "numbers": numbers}
    if (teams == 0) map["colors"] = colors
    Scene.goTo("scene/gameplay.wren:GameplayScene", map)
  }

  network_() {
    if (!Multiplayer.online) return
    var room = Net.room
    var host = Multiplayer.isHost
    var changed = host && room.sync(Net.clients)
    var message = Net.peek()
    while (message != null) {
      var from = message[0]
      var parts = message[1]
      Net.drop()
      if (host && parts[0] == "req") {
        if (parts[1] == "ready") room.toggle(from)
        changed = true
      } else if (!host && parts[0] == "room") {
        room.decode(parts[1], parts[2])
      } else if (!host && parts[0] == "start") {
        Net.match = Num.fromString(parts[1])
        enter_(Num.fromString(parts[2]), parts[3])
        return
      }
      message = Net.peek()
    }
    if (host && (changed || _tick % 60 == 0)) share_()
  }

  update(dt) {
    _clock = _clock + 1
    _tick = _tick + 1
    BolicceAudio.update(0)
    Music.menu()
    Music.tick()
    if (_leaving) return
    if (_flight != null) {
      _flight.step()
      if (_flight.done) _flight = null
      return
    }
    watch_()
    if (_screen == "lobby") network_()
    if (_leaving) return
    if (_pick != null) {
      if (current_room_.count < 2) {
        _pick = null
      } else if (_pick >= 0 && current_room_.find(_pick) == null) {
        _pick = -1
      }
    }
    var items = items_()
    var step = Menu.input(items, _focus, Fn.new {|button| any_(button) })
    _focus = step[0]
    if (step[1] == null) return
    if (step[1] == "back") {
      back_()
    } else {
      choose_(items[_focus], step[2])
    }
  }

  title_() {
    if (_screen == "root") return null
    var names = {"play": "LET'S ROLL!", "multiplayer": "MULTIPLAYER", "local": "LOCAL", "online": "ONLINE", "browse": "ROOMS", "lobby": "ROOM", "custom": "CUSTOMIZE", "options": "OPTIONS", "exit": "EXIT"}
    return I18n.t(names[_screen])
  }

  status_() {
    if (_screen != "lobby") return null
    if (_note != null) return I18n.t(_note)
    var room = Net.room
    if (!Multiplayer.online || room.find(Multiplayer.playerId) == null) return I18n.t("Connecting...")
    if (room.count < 2) return I18n.t("Waiting for players")
    if (!room.balanced) return I18n.t("Teams are unbalanced")
    if (!room.ready) return I18n.t("Waiting for everyone to be ready")
    return I18n.t(Multiplayer.isHost ? "Ready to start" : "Waiting for the host")
  }

  notes_() {
    if (_screen == "lobby" || _screen == "local") return null
    var out = []
    if (_note != null) out.add(I18n.t(_note))
    if (_screen == "exit") out.add(I18n.t("Close the game?"))
    if (_screen == "online" && !_rooms) {
      out.add(I18n.t("No in-game rooms here"))
      out.add(I18n.t("Use the RetroArch Netplay menu"))
    } else if (_screen == "browse") {
      if (Multiplayer.loading) {
        out.add(I18n.t("Loading..."))
      } else if (Multiplayer.listing_ == 3) {
        out.add(I18n.t("Could not read the list"))
      } else if (Multiplayer.roomCount_ == 0) {
        out.add(I18n.t("No rooms yet"))
      }
    }
    return out.count == 0 ? null : out
  }

  view_() {
    var items = items_()
    var view = Menu.view(items, _focus.min(items.count - 1), {"title": title_(), "status": status_(), "notes": notes_(), "table": table_()})
    view["frame"] = (_clock / Settings.screenTicks).floor
    return view
  }

  draw() {
    Palette.current = 0
    Models.sync()
    Glow.beat = Music.swell
    Glow.swell = Music.pulse
    Glow.count = Music.mark
    Glow.strong = Music.strong
    Models.scenery()
    Models.menu(view_())
    if (_screen == "custom" && _flight == null) Models.showcase(0, Style.ball, _clock / 40)
    Glow.streak = 0
    Models.glow(Game.time, false)
    if (_flight == null) {
      Ui.rect(0.25, 0.915, 0.5, 0.056, Ui.panel)
      var room = _screen == "local" || _screen == "lobby"
      Ui.center(room ? hint_() : I18n.t("D-pad chooses     A confirms     B back"), 0.5, 0.917, 0.037, Ui.light)
    }
    if (!_flown) Ui.veil(_clock)
  }

  save() { [_players, _teams, _focus, Settings.level, _clock, _screen, _rooms, _note, _pick] }

  load(state) {
    _players = state[0]
    _teams = state[1]
    _focus = state[2]
    Settings.restore(state[3])
    _clock = state[4]
    _screen = state[5]
    _rooms = state[6]
    _note = state[7]
    _pick = state[8]
  }
}
