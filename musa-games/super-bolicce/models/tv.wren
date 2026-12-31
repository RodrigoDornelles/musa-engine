import "config/fonts" for Fonts
import "models/logo" for Logo
import "logic/score" for Score
import "logic/teams" for Teams
import "logic/stakes" for Stakes
import "logic/split" for Split
import "logic/prompt" for Prompt
import "config/palette" for Palette
import "config/tuning" for Tuning

class Tv {
  static width { 512 }
  static height { 256 }
  static halfWidth { 1.5 }
  static bottom { 0.9 }
  static top { 2.4 }
  static z { 19.8 }

  static canvas {
    if (__canvas == null) {
      __canvas = Canvas.new(width, height)
      __big = Fonts.get(100)
      __title = Fonts.get(30)
      __row = Fonts.get(26)
      __sum = Fonts.get(21)
      __small = Fonts.get(18)
      __huge = Fonts.get(58)
      __led = Fonts.get(46)
      __tight = Fonts.get(36)
      __low = Canvas.new(width, 64)
    }
    return __canvas
  }

  static build() {
    var screen = canvas
    __models = [
      quad_(screen, 0, 256, 1),
      quad_(screen, 0, 192, 0.75),
      quad_(screen, 0, 160, 0.625),
      quad_(__low, 192, 256, 1),
      quad_(__low, 160, 256, 1)
    ]
    __painted = false
    __drawn = null
    __mode = "full"
    return __models
  }

  static quad_(screen, from, to, v) {
    var up = Vec3.new(0, 1, 0)
    var high = top - (top - bottom) * from / height
    var low = top - (top - bottom) * to / height
    var positions = [Vec3.new(halfWidth, low, z), Vec3.new(-halfWidth, low, z), Vec3.new(-halfWidth, high, z), Vec3.new(halfWidth, high, z)]
    var uvs = [Vec2.new(0, v), Vec2.new(1, v), Vec2.new(1, 0), Vec2.new(0, 0)]
    var model = Model.mesh(positions, [0, 1, 2, 0, 2, 3], Vec4.white, [up, up, up, up], uvs)
    model.texture = screen.texture
    return model
  }

  static draw() {
    if (__shakes == null) __shakes = [Vec3.zero, Vec3.new(0.015, 0, 0), Vec3.new(-0.015, 0, 0)]
    var at = __shakes[__shake]
    if (__mode == "low") {
      Draw.model(__models[1], at)
      Draw.model(__models[3], at)
    } else if (__mode == "led") {
      Draw.model(__models[2], at)
      Draw.model(__models[4], at)
    } else {
      Draw.model(__models[0], at)
    }
  }

  static neon { Palette.neon }
  static soft { Vec4.new(0.95, 0.92, 0.97, 1) }
  static dim { Vec4.new(0.6, 0.57, 0.66, 1) }
  static back { Vec4.new(0.035, 0.02, 0.05, 1) }
  static line { Vec4.new(0.34, 0.05, 0.42, 1) }

  static label_(result, gutter) {
    if (result == null) return ""
    if (result == "miss" && gutter) return "CANALETA"
    if (result == "strike") return "STRIKE!"
    if (result == "spare") return "SPARE!"
    if (result == "miss") return "NADA"
    return result == "1" ? "1 PINO" : "%(result) PINOS"
  }

  static slideTicks_ { 8 }
  static slides_ { 3 }

  static paint(result, tick, player, view) {
    var menu = player == null
    var waiting = result != null && tick < 0
    __shake = waiting ? (view["frame"] % 2 == 0 ? 1 : 2) : 0
    var split = menu ? null : view["split"]
    var converted = result == "spare" && split != null
    var named = result == "spare" && view["leave"] != null
    var big = result == "strike" || (result == "spare" && !named)
    var streak = menu || result != "strike" ? 0 : view["streak"]
    var party = !waiting && result != null && result != "over" && tick < view["party"]
    var ceremony = !waiting && result == "over" && view["celebrating"]
    var slide = party || ceremony ? (tick / slideTicks_).floor.min(slides_) : slides_
    var first = menu ? view["focus"] : Score.signature(view["rolls"])
    var second = view["teams"]
    var third = menu ? view["players"] : view["focus"]
    var fourth = menu ? view["quality"] : view["gutter"]
    var frame = view["frame"]
    var stake = menu || result != null ? "" : view["stake"]
    var lit = menu || waiting ? null : view["pins"]
    var choice = menu || waiting || result == null || result == "over" ? null : view["choice"]
    var following = choice == null ? null : view["next"]
    var mode = "full"
    if (menu || ceremony || (party && big && choice == null)) {
      mode = "low"
    } else if (result == null) {
      mode = "led"
    }
    var changed = !__painted || __result != result || __party != party || __slide != slide || __player != player ||
        __first != first || __second != second || __third != third || __fourth != fourth || __stake != stake || __mode != mode || __ceremony != ceremony || __waiting != waiting || __lit != lit || __choice != choice || __following != following
    if (stake != "" && (!__painted || __stake != stake)) {
      __parts = stake.split("  ·  ")
      __start = frame
    }
    var beat = mode == "led" && stake != "" ? beat_(frame) : frame
    var moved = mode != "full" && (changed || __drawn != beat)
    __painted = true
    __result = result
    __party = party
    __slide = slide
    __player = player
    __first = first
    __second = second
    __third = third
    __fourth = fourth
    __stake = stake
    __mode = mode
    __ceremony = ceremony
    __waiting = waiting
    __lit = lit
    __choice = choice
    __following = following
    __drawn = beat
    if (changed) {
      var screen = canvas
      if (waiting) {
        screen.clear(back)
        faixa_(screen, 160)
      } else if (menu) {
        menu_(screen, view)
      } else if (ceremony) {
        ceremony_(screen, view["rolls"], view["teams"], slide)
      } else if (party && named) {
        named_(screen, Teams.tag(player, view["teams"]), view["leave"], slide)
      } else if (party) {
        var note = view["broken"] ? "SEQUÊNCIA QUEBRADA" : null
        var text = result == "strike" ? Stakes.title(streak) : label_(result, fourth)
        if (converted) {
          text = "SPLIT!"
          note = null
        } else if (split != null && !big && view["fresh"]) {
          note = null
          text = "SPLIT!"
        }
        party_(screen, text, slide, big, note, lit, choice != null)
      } else if (result == null) {
        turn_(screen, player, view["rolls"], view["teams"], stake, view["last"], lit)
      } else {
        board_(screen, result, player, view["rolls"], view["teams"], view["focus"], fourth)
      }
      if (choice != null) prompt_(screen, choice, following)
    }
    if (!moved) return
    if (menu) {
      grid_(__low, frame)
      names_(__low, view["teams"], view["players"])
    } else if (ceremony) {
      grid_(__low, frame)
      bulbs_(__low, frame)
    } else if (result == "strike") {
      var more = Score.done(view["rolls"][player]) ? "" : "  ·  PLAY AGAIN!"
      ticker_(__low, "%(Teams.tag(player, view["teams"]))  ·  STRIKE%(more)          ", frame)
    } else if (result != null) {
      ticker_(__low, "%(Teams.tag(player, view["teams"]))  ·  %(split != null ? "SPLIT CONVERTIDO" : label_(result, fourth))  ·  ", frame)
    } else if (stake == "") {
      grid_(__low, frame)
    } else {
      led_(__low, beat)
    }
  }

  static sky_(screen, horizon) {
    screen.clear(back)
    var bands = (horizon / 8).ceil
    for (i in 0...bands) {
      var t = i / bands
      screen.rect(0, i * 8, width, 8, Vec4.new(0.04 + 0.22 * t, 0.015, 0.1 + 0.18 * t, 1))
    }
  }

  static sun_(screen, horizon, radius, alpha) {
    var y = horizon - radius
    while (y < horizon) {
      var drop = horizon - y
      var half = (radius * radius - drop * drop).max(0).sqrt.floor
      var t = 1 - drop / radius
      var gap = t > 0.45 && (y / 6).floor % 2 == 0
      if (!gap) screen.rect(256 - half, y, half * 2, 3, Vec4.new(1, 0.74 - 0.62 * t, 0.2 + 0.55 * t, alpha))
      y = y + 3
    }
  }

  static grid_(screen, frame) {
    var w = screen.width
    var h = screen.height
    var unit = (w / 256).floor
    screen.clear(Vec4.new(0.035, 0.008, 0.07, 1))
    var color = Vec4.new(0.62, 0.08, 0.78, 1)
    for (k in -6..6) {
      var near = w / 2 + k * w / 7
      var far = w / 2 + k * w / 26
      var y = 0
      while (y < h) {
        var lean = (near - far) * 4 / h
        screen.rect(far + (near - far) * y / h + lean.min(0), y, lean.abs + unit + 1, 4, color)
        y = y + 4
      }
    }
    for (i in 0...5) {
      var t = (i + (frame % 8) / 8) / 5
      screen.rect(0, t * t * h, w, t > 0.5 ? 3 : 2, color)
    }
    screen.rect(0, 0, w, 2, neon)
  }

  static beat_(frame) {
    var local = (frame - __start) % 54
    var part = (((frame - __start) / 54).floor % __parts.count)
    var shift = 0
    if (local < 9) shift = (local - 9) / 9
    if (local >= 45) shift = (local - 44) / 9
    return part * 4096 + (shift * 512).floor
  }

  static led_(screen, beat) {
    var part = ((beat + 2048) / 4096).floor
    var shift = beat - part * 4096
    var text = __parts[part]
    var off = Vec4.new(0.035, 0.008, 0.05, 1)
    var mask = Vec4.new(0.035, 0.008, 0.05, 0.65)
    screen.clear(off)
    var font = __led.width(text) > 500 ? __tight : __led
    screen.text(font, text, (256 - font.width(text) / 2 + shift).floor, middle_(font, 0, 64), Vec4.new(1, 0.5, 0.95, 1))
    var column = 0
    while (column < width) {
      screen.rect(column, 0, 1, 64, mask)
      column = column + 4
    }
    var row = 0
    while (row < 64) {
      screen.rect(0, row, width, 1, mask)
      row = row + 4
    }
    screen.rect(0, 0, width, 2, neon)
  }

  static ticker_(screen, text, frame) {
    screen.clear(neon)
    var span = __title.width(text).ceil.max(1)
    var x = frame * 9 % span - span
    var y = middle_(__title, 0, screen.height)
    while (x < screen.width) {
      screen.text(__title, text, x, y, back)
      x = x + span
    }
    screen.rect(0, 0, screen.width, 3, soft)
  }

  static bulbs_(screen, frame) {
    var x = 6
    var i = 0
    while (x < screen.width) {
      var color = (i + (frame / 2).floor) % 3 == 0 ? soft : line
      screen.rect(x, 4, 8, 8, color)
      screen.rect(screen.width - x - 8, screen.height - 12, 8, 8, color)
      x = x + 24
      i = i + 1
    }
  }

  static ceremony_(screen, rolls, teams, slide) {
    var winners = Teams.winners(rolls, teams)
    var solo = rolls.count == 1
    var tie = winners.count > 1
    var points = Teams.total(rolls, teams, winners[0])
    var headline = solo ? "FIM DE JOGO" : (tie ? "EMPATE" : "VENCEU")
    var name = solo ? "%(points)" : winners.map {|side| Stakes.name(teams, side) }.join("  ")
    var x = 256 - (slides_ - slide) * 170
    sky_(screen, 192)
    sun_(screen, 192, 150, 0.6)
    faixa_(screen, 150)
    center_(screen, __title, headline, 256, 4, soft)
    chrome_(screen, name, x, 34, 112)
    var foot = solo ? "PONTOS" : "%(points) PONTOS"
    var span = __title.width(foot).ceil + 32
    screen.rect(256 - (span / 2).floor, 150, span, 36, back)
    center_(screen, __title, foot, 256, middle_(__title, 150, 36), tie || solo ? soft : Palette.of(winners[0]))
  }

  static pins_(screen, lit, x, y, step, rise, radius) {
    var down = Vec4.new(0.2, 0.12, 0.26, 1)
    for (i in 0...10) {
      var cx = x + Split.columns[i] * step
      var cy = y + (3 - Split.rows[i]) * rise
      var color = lit & (1 << i) != 0 ? soft : down
      var dy = -radius
      while (dy < radius) {
        var mid = dy + 1.5
        var half = (radius * radius - mid * mid).max(0).sqrt.round
        screen.rect(cx - half, cy + dy, half * 2, 3, color)
        dy = dy + 3
      }
    }
  }

  static faixa_(screen, base) {
    var colors = [Vec4.new(1, 0.16, 0.78, 1), Vec4.new(0.63, 0.16, 1, 1), Vec4.new(0.16, 0.47, 1, 1), Vec4.new(0, 0.86, 1, 1)]
    for (i in 0...colors.count) {
      var x = 0
      while (x < width) {
        screen.rect(x, base - x * 0.14 + i * 14, 8, 10, colors[i])
        x = x + 8
      }
    }
  }

  static chrome_(screen, text, x, y, h) {
    var font = __big.width(text) > 470 ? __huge : __big
    if (font.width(text) > 500) font = __title
    var left = (x - font.width(text) / 2).floor
    var top = middle_(font, y, h)
    var edge = Vec4.new(0.12, 0, 0.2, 1)
    for (dx in [-5, 5]) {
      screen.text(font, text, left + dx, top - 4, edge)
      screen.text(font, text, left + dx, top + 7, edge)
    }
    screen.text(font, text, left, top + 4, Vec4.new(1, 0.3, 0.85, 1))
    screen.text(font, text, left, top + 2, Vec4.new(0.25, 0.35, 1, 1))
    screen.text(font, text, left, top - 2, Vec4.new(0.45, 0.85, 1, 1))
    screen.text(font, text, left, top, Vec4.new(0.96, 0.97, 1, 1))
  }

  static left_(screen, font, text, x, y, color) { screen.text(font, text, x, y, color) }
  static right_(screen, font, text, x, y, color) { screen.text(font, text, (x - font.width(text)).floor, y, color) }
  static center_(screen, font, text, x, y, color) { screen.text(font, text, (x - font.width(text) / 2).floor, y, color) }
  static middle_(font, y, h) { y + ((h - font.lineHeight) / 2).floor }

  static button_(screen, font, label, x, y, w, h, focused, idle, ink) {
    screen.rect(x, y, w, h, focused ? neon : line)
    screen.rect(x + 2, y + 2, w - 4, h - 4, focused ? Vec4.new(0.5, 0.02, 0.6, 1) : idle)
    center_(screen, font, label, x + w / 2, middle_(font, y, h), ink)
  }

  static logo_(screen, y, scale, grow, color) {
    for (r in Logo.rects) screen.rect(256 + (r[0] - 160) * scale - grow, y + (r[1] - 100) * scale - grow, r[2] * scale + grow * 2, r[3] * scale + grow * 2, color)
  }

  static menu_(screen, view) {
    var focus = view["focus"]
    var teams = view["teams"]
    var players = view["players"]
    var quality = view["quality"]
    sky_(screen, 192)
    sun_(screen, 192, 186, 0.85)
    logo_(screen, 24, 0.42, 3, back)
    logo_(screen, 24, 0.42, 0, soft)
    var items = ["JOGAR", "MODO    %(Teams.label(teams))", "JOGADORES    %(players)", "GRÁFICOS    %(quality)"]
    for (i in 0...items.count) {
      var text = focus == i && i > 0 ? "<  %(items[i])  >" : items[i]
      button_(screen, __row, text, 66, 48 + i * 36, 380, 33, focus == i, Vec4.new(0.035, 0.02, 0.05, 0.86), soft)
    }
  }

  static names_(screen, teams, players) {
    var parts = []
    for (side in 0...(teams == 0 ? players : teams)) {
      var names = Teams.tag(side, 0)
      if (teams > 0) names = "%(Teams.name(side)): " + Teams.members(players, teams, side).map {|i| Teams.tag(i, 0) }.join(" ")
      parts.add(names)
    }
    var gap = teams == 0 ? 22 : 36
    var span = -gap
    for (part in parts) span = span + __sum.width(part) + gap
    var x = 256 - (span / 2).floor
    screen.rect(x - 14, 24, span + 28, 30, back)
    for (side in 0...parts.count) {
      left_(screen, __sum, parts[side], x, middle_(__sum, 24, 30), Palette.of(side))
      x = x + __sum.width(parts[side]) + gap
    }
  }

  static score_(rolls) { Score.pending(rolls) ? "–" : "%(Score.total(rolls))" }

  static turn_(screen, player, rolls, teams, stake, last, lit) {
    var team = Teams.of(player, teams)
    var tint = Palette.of(team)
    var list = rolls[player]
    if (lit != null) {
      screen.clear(back)
      screen.rect(0, 0, 16, height, tint)
      var tag = Teams.tag(player, teams)
      var font = __big.width(tag) <= 130 ? __big : __huge
      var score = score_(list)
      var small = font.width(tag) + __huge.width(score) > 196 ? __title : __huge
      left_(screen, font, tag, 32, middle_(font, 0, 92), tint)
      right_(screen, small, score, 244, middle_(small, 0, 92), soft)
      screen.rect(32, 92, 212, 3, neon)
      var ball = last ? "ÚLTIMA!" : "BOLA %(Score.currentBall(list))"
      left_(screen, __huge, ball, 32, middle_(__huge, 98, 60), soft)
      pins_(screen, lit, 278, 22, 34, 39, 18)
      return
    }
    if (stake == "") {
      sky_(screen, 160)
      sun_(screen, 160, 118, 0.34)
    } else {
      screen.clear(back)
    }
    screen.rect(0, 0, 16, height, tint)
    left_(screen, __big, Teams.tag(player, teams), 36, -16, tint)
    right_(screen, __big, score_(list), 488, -16, soft)
    screen.rect(36, 98, 452, 3, neon)
    if (last) {
      chrome_(screen, "ÚLTIMA BOLA!", 264, 104, 56)
    } else {
      center_(screen, __huge, "FRAME %(Score.currentFrame(list) + 1)  BOLA %(Score.currentBall(list))", 264, middle_(__huge, 101, 59), soft)
    }
  }

  static prompt_(screen, choice, following) {
    var asking = Prompt.asking(choice)
    if (asking) {
      screen.rect(0, 176, 512, 80, back)
      screen.rect(0, 176, 512, 2, neon)
      center_(screen, __title, "ABANDONAR A PARTIDA?", 256, middle_(__title, 180, 36), soft)
    }
    var go = following == null ? "CONTINUAR" : "CONTINUAR  ·  %(following)"
    var labels = asking ? ["SIM, SAIR", "NÃO"] : ["MENU", go]
    var chosen = choice == Prompt.go || choice == Prompt.stay ? 1 : 0
    for (i in 0...2) {
      var font = __row.width(labels[i]) > 214 ? __sum : __row
      button_(screen, font, labels[i], 20 + i * 246, 218, 226, 36, chosen == i, back, chosen == i ? soft : dim)
    }
  }

  static named_(screen, tag, name, slide) {
    screen.clear(back)
    var x = 256 - (slides_ - slide) * 170
    center_(screen, __title, tag, 256, 40, neon)
    var font = __big.width(name) > 490 ? __huge : __big
    center_(screen, font, name, x, middle_(font, 40, 180), soft)
  }

  static party_(screen, text, slide, big, note, lit, asking) {
    screen.clear(back)
    var x = 256 - (slides_ - slide) * 170
    if (!big && lit != null) {
      center_(screen, __big, text, x, -12, soft)
      pins_(screen, lit, 136, 112, 40, 30, 13)
      return
    }
    if (!big) {
      var font = __big.width(text) > 490 ? __huge : __big
      center_(screen, font, text, x, middle_(font, 0, asking ? 200 : height), soft)
      if (note != null) center_(screen, __title, note, 256, asking ? 170 : 200, neon)
      return
    }
    faixa_(screen, 130)
    chrome_(screen, text, x, 0, lit == null ? 160 : 112)
    if (lit != null) {
      screen.rect(170, 112, 172, 78, back)
      pins_(screen, lit, 184, 122, 24, 18, 9)
    }
    if (note != null) {
      var span = __title.width(note).ceil + 28
      screen.rect(256 - (span / 2).floor, 152, span, 34, back)
      center_(screen, __title, note, 256, middle_(__title, 152, 34), soft)
    }
  }

  static header_(screen, result, player, rolls, teams, gutter) {
    if (result == "over") {
      var winners = Teams.winners(rolls, teams)
      var text = "FIM DE JOGO"
      if (rolls.count > 1) {
        if (winners.count > 1) {
          text = "EMPATE"
        } else {
          text = teams == 0 ? "VENCEU %(Teams.tag(winners[0], 0))" : "VENCEU O TIME %(Teams.name(winners[0]))"
        }
      }
      var tint = rolls.count > 1 && winners.count == 1 ? Palette.of(winners[0]) : soft
      center_(screen, __title, text, 256, 0, tint)
      if (teams == 0) return
      var w = 512 / teams
      for (team in 0...teams) {
        if (winners.contains(team)) screen.rect(team * w + 16, 36, w - 32, 28, Palette.scale(team, 0.35))
        center_(screen, __row, "TIME %(Teams.name(team))  %(Teams.total(rolls, teams, team))", team * w + w / 2, 33, Palette.of(team))
      }
      return
    }
    if (teams > 0) {
      var w = 512 / teams
      for (team in 0...teams) {
        if (team == Teams.of(player, teams)) screen.rect(team * w + 8, 2, w - 16, 32, Palette.scale(team, 0.25))
        center_(screen, __row, "TIME %(Teams.name(team))  %(Teams.total(rolls, teams, team))", team * w + w / 2, 3, Palette.of(team))
      }
      return
    }
    left_(screen, __title, Teams.tag(player, 0), 14, 2, Palette.of(player))
    center_(screen, __title, label_(result, gutter), 256, 2, neon)
    right_(screen, __title, "FRAME %(Score.shownFrame(rolls[player], true))", 504, 2, dim)
  }

  static board_(screen, result, player, rolls, teams, focus, gutter) {
    var over = result == "over"
    screen.clear(back)
    header_(screen, result, player, rolls, teams, gutter)
    var top = over && teams > 0 ? 70 : 40
    screen.rect(0, top - 4, 512, 2, neon)
    var order = over ? Teams.ranking(rolls, teams) : Teams.order(rolls.count, teams)
    var gap = 6
    var area = 216 - top - (teams > 0 ? (teams - 1) * gap : 0)
    var h = (area / Tuning.players).floor
    var rowFont = h < 30 ? __sum : __row
    var y = top + ((area - rolls.count * h) / 2).floor
    var previous = -1
    for (i in order) {
      var team = Teams.of(i, teams)
      if (teams > 0 && previous >= 0 && team != previous) {
        screen.rect(0, y + 2, 512, 2, neon)
        y = y + gap
      }
      previous = team
      var current = i == player && !over
      var tint = Palette.of(team)
      if (current) screen.rect(0, y, 512, h - 2, Palette.scale(team, 0.25))
      screen.rect(0, y, 4, h - 2, tint)
      var marks = Score.marks(rolls[i])
      var markY = middle_(rowFont, y, h - 2)
      left_(screen, rowFont, Teams.tag(i, teams), 7, middle_(rowFont, y, h - 2), tint)
      var x = 70
      for (f in 0...10) {
        var w = f == 9 ? 58 : 36
        screen.rect(x, y, 1, h - 2, line)
        if (f < marks.count) {
          var text = marks[f].join(" ")
          var font = rowFont
          if (font.width(text) > w - 7) font = __sum
          if (font.width(text) > w - 7) font = __small
          center_(screen, font, text, x + w / 2 + 1, font == rowFont ? markY : markY + 3, soft)
        }
        x = x + w
      }
      screen.rect(x, y, 1, h - 2, line)
      var font = h < 30 ? __sum : __title
      right_(screen, font, score_(rolls[i]), 508, middle_(font, y, h - 2), current ? tint : soft)
      screen.rect(0, y + h - 2, 512, 1, line)
      y = y + h
    }
    if (over && focus >= 0) {
      var labels = ["JOGAR DE NOVO", "MENU"]
      for (i in 0...2) {
        button_(screen, __row, labels[i], 20 + i * 246, 218, 226, 36, focus == i, back, focus == i ? soft : dim)
      }
    }
  }
}
