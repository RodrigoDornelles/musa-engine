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
      __tight = Fonts.get(36)
      __low = Canvas.new(width, 64)
    }
    return __canvas
  }

  static eye { Vec3.new(0, 1.75, 15.9) }
  static look { Vec3.new(0, 1.5, z) }

  static build() {
    var screen = canvas
    __menuKey = null
    __models = [
      quad_(screen, 0, 256, 1),
      quad_(screen, 0, 192, 0.75),
      quad_(screen, 0, 216, 0.84375),
      quad_(__low, 192, 256, 1),
      quad_(__low, 216, 256, 0.625)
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
    } else if (__mode == "line") {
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
  static line { Vec4.new(neon.x * 0.39, neon.y * 0.39, neon.z * 0.42, 1) }
  static pink { Vec4.new(1, 0.16, 0.73, 1) }
  static purple { Vec4.new(0.627, 0.235, 1, 1) }
  static cyan { Vec4.new(0, 0.86, 1, 1) }
  static ink { Vec4.new(0.063, 0, 0.086, 1) }
  static faint { Vec4.new(0.667, 0.608, 0.745, 1) }

  static label_(result, gutter) {
    if (result == null) return ""
    if (result == "miss" && gutter) return I18n.t("GUTTER")
    if (result == "strike") return "STRIKE!"
    if (result == "spare") return "SPARE!"
    if (result == "miss") return I18n.t("MISS")
    return result == "1" ? I18n.t("1 PIN") : I18n.t("{0} PINS", [result])
  }

  static slideTicks_ { 8 }
  static slides_ { 3 }

  static paint(result, tick, player, view) {
    if (__menuKey != null) __painted = false
    __menuKey = null
    var waiting = result != null && tick < 0
    __shake = waiting ? (view["frame"] % 2 == 0 ? 1 : 2) : 0
    var split = view["split"]
    var converted = result == "spare" && split != null
    var big = result == "strike" || result == "spare"
    var streak = view["streak"]
    var party = !waiting && result != null && result != "over" && tick < view["party"]
    var ceremony = !waiting && result == "over" && view["celebrating"]
    var slide = party || ceremony ? (tick / slideTicks_).floor.min(slides_) : slides_
    var first = Score.signature(view["rolls"])
    var second = view["teams"]
    var third = view["focus"]
    var fourth = view["gutter"]
    var frame = view["frame"]
    var stake = result != null ? "" : view["stake"]
    var lit = waiting ? null : view["pins"]
    var choice = waiting || result == null || result == "over" ? null : view["choice"]
    var following = choice == null ? null : view["next"]
    var call = ""
    if (!waiting && result == null) {
      var leave = view["leave"]
      var key = Score.signature(view["rolls"]) * 8 + player
      if (__key != key || __leave != leave) __text = call_(player, view)
      __key = key
      __leave = leave
      call = __text
    }
    var mode = "full"
    if (ceremony) {
      mode = "low"
    } else if (result == null) {
      mode = "line"
    }
    var changed = !__painted || __result != result || __party != party || __slide != slide || __player != player ||
        __first != first || __second != second || __third != third || __fourth != fourth || __stake != stake || __mode != mode || __ceremony != ceremony || __waiting != waiting || __lit != lit || __choice != choice || __following != following || __call != call
    if (stake != "" && (!__painted || __stake != stake)) {
      __parts = stake.split("  ·  ")
      __start = frame
    }
    var strike = call != "" && view["leave"] == null
    var beat = frame
    if (call != "") {
      beat = strike ? view["pulses"] % 2 : 0
    } else if (result == null && stake != "") {
      beat = beat_(frame)
    }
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
    __call = call
    __drawn = beat
    if (changed) {
      var screen = canvas
      if (waiting) {
        screen.clear(back)
        faixa_(screen, 160)
      } else if (ceremony) {
        ceremony_(screen, view["rolls"], view["teams"], slide)
      } else if (party) {
        var note = view["broken"] ? I18n.t("STREAK BROKEN") : null
        var text = view["fieldGoal"] ? "FIELD GOAL" : label_(result, fourth)
        var over = null
        if (result == "strike") {
          over = Stakes.run(streak)
        } else if (result == "spare") {
          over = view["opening"] != null ? view["opening"] : (view["leave"] != null ? view["leave"] : (converted ? "SPLIT" : null))
        } else if (result != "miss") {
          text = null
        }
        screen.clear(night)
        var bottom = 216
        party_(screen, text, over, result == "spare" ? Vec4.new(0.8, 0.59, 1, 1) : cyan, slide, big, note, big ? null : lit, bottom)
        top_(screen, player, view["rolls"], view["teams"], true)
      } else if (result == null) {
        turn_(screen, player, view["rolls"], view["teams"], view["leave"] == null ? Stakes.run(streak) : null, lit)
      } else {
        board_(screen, result, player, view["rolls"], view["teams"], view["focus"], view["online"])
      }
      if (choice != null) prompt_(screen, choice, following)
    }
    if (!moved) return
    if (ceremony) {
      grid_(__low, frame)
      bulbs_(__low, frame)
    } else if (call != "") {
      var color = strike ? pink : purple
      if (strike && beat == 1) color = Vec4.new(0.45, 0.04, 0.34, 1)
      line_(__low, call, color)
    } else if (stake == "") {
      grid_(__low, frame, Vec4.new(neon.x * 0.72, neon.y * 0.72, neon.z * 0.78, 1), neon)
    } else {
      led_(__low, beat)
    }
  }

  static call_(player, view) {
    var leave = view["leave"]
    if (leave != null) return leave
    var rolls = view["rolls"][player]
    var streak = view["streak"]
    if (streak == 0 || Score.done(rolls)) return ""
    return "%(streak > 1 ? "%(streak)x " : "")STRIKE  -  PLAY AGAIN!"
  }

  static line_(screen, text, color) {
    screen.clear(color)
    var font = __title.width(text) > 500 ? __sum : __title
    center_(screen, font, text, 256, middle_(font, 0, 40), Vec4.white)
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

  static grid_(screen, frame) { grid_(screen, frame, Vec4.new(0.62, 0.08, 0.78, 1), Vec4.new(0.87, 0.02, 1, 1)) }

  static grid_(screen, frame, color, edge) {
    var w = screen.width
    var h = screen.height
    var unit = (w / 256).floor
    screen.clear(Vec4.new(0.035, 0.008, 0.07, 1))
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
      var t = (i + (8 - frame % 8) / 8) / 5
      screen.rect(0, t * t * h, w, t > 0.5 ? 3 : 2, color)
    }
    screen.rect(0, 0, w, 2, edge)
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
    var font = __tight.width(text) > 500 ? __title : __tight
    screen.text(font, text, (256 - font.width(text) / 2 + shift).floor, middle_(font, 0, 40), Palette.bright(Palette.current, 0.5))
    var column = 0
    while (column < width) {
      screen.rect(column, 0, 1, 40, mask)
      column = column + 4
    }
    var row = 0
    while (row < 40) {
      screen.rect(0, row, width, 1, mask)
      row = row + 4
    }
    screen.rect(0, 0, width, 2, neon)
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
    var headline = I18n.t(solo ? "GAME OVER" : (tie ? "TIE" : "WINNER"))
    var name = solo ? "%(points)" : winners.map {|side| Stakes.name(teams, side) }.join("  ")
    var x = 256 - (slides_ - slide) * 170
    sky_(screen, 192)
    sun_(screen, 192, 150, 0.6)
    faixa_(screen, 150)
    center_(screen, __title, headline, 256, 4, soft)
    chrome_(screen, name, x, 34, 112)
    var foot = solo ? I18n.t("POINTS") : I18n.t("{0} POINTS", [points])
    var span = __title.width(foot).ceil + 32
    screen.rect(256 - (span / 2).floor, 150, span, 36, back)
    center_(screen, __title, foot, 256, middle_(__title, 150, 36), tie || solo ? soft : Palette.of(winners[0]))
  }

  static disc_(screen, cx, cy, radius, color) {
    var dy = -radius
    while (dy < radius) {
      var mid = dy + 1.5
      var half = (radius * radius - mid * mid).max(0).sqrt.round
      screen.rect(cx - half, cy + dy, half * 2, 3, color)
      dy = dy + 3
    }
  }

  static pins_(screen, lit, x, y, step, rise, radius) {
    var down = Vec4.new(0.2, 0.12, 0.26, 1)
    for (i in 0...10) {
      disc_(screen, x + Split.columns[i] * step, y + (3 - Split.rows[i]) * rise, radius, lit & (1 << i) != 0 ? soft : down)
    }
  }

  static grid_pins_(screen, lit) { pins_(screen, lit, 205, 116, 17, 26, 11) }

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

  static logo_(screen, y, scale, grow, color) {
    for (r in Logo.rects) screen.rect(256 + (r[0] - 160) * scale - grow, y + (r[1] - 100) * scale - grow, r[2] * scale + grow * 2, r[3] * scale + grow * 2, color)
  }

  static setting_(screen, horizon, radius) {
    var y = horizon - radius
    while (y < horizon) {
      var drop = horizon - y
      var half = (radius * radius - drop * drop).max(0).sqrt.floor
      var t = 1 - drop / radius
      var gap = (t > 0.64 && t < 0.68) || (t > 0.77 && t < 0.83) || (t > 0.9 && t < 0.95)
      if (!gap) screen.rect(256 - half, y, half * 2, 3, Vec4.new(1, 0.74 - 0.56 * t, 0.2 + 0.5 * t, 1))
      y = y + 3
    }
  }

  static palm_(screen, x, base, reach, lean) { palm_(screen, x, base, reach, lean, Vec4.new(0.035, 0.008, 0.07, 1)) }

  static palm_(screen, x, base, reach, lean, color) {
    for (i in 0...reach) {
      if (i % 3 == 0) {
        var k = i / reach
        screen.rect(x + (lean * k * k).floor - 3, base - i - 3, (8 - 3 * k).floor, 3, color)
      }
    }
    var cx = x + lean
    var cy = base - reach
    for (frond in [[-46, 10], [-36, -12], [-12, -24], [16, -22], [40, -8], [46, 14]]) {
      for (i in 0...18) {
        var k = i / 17
        var size = (7 - 5 * k).floor
        screen.rect(cx + (frond[0] * k).floor, cy + (frond[1] * k + 14 * k * k).floor, size + 2, size, color)
      }
    }
  }

  static menu(view) {
    __shake = 0
    var root = view["title"] == null
    var mode = root ? "low" : "full"
    var changed = __menuKey != view["key"] || __mode != mode
    var moved = root && (changed || __drawn != view["frame"])
    if (changed) page_(canvas, view)
    if (moved) {
      grid_(__low, view["frame"])
      items_(__low, view["items"], 192)
    }
    __menuKey = view["key"]
    __mode = mode
    __drawn = view["frame"]
  }

  static page_(screen, view) {
    var title = view["title"]
    if (title == null) {
      sky_(screen, 192)
      setting_(screen, 192, 130)
      palm_(screen, 44, 192, 118, 18)
      palm_(screen, 468, 192, 118, -18)
      palm_(screen, 96, 192, 66, -10)
      palm_(screen, 416, 192, 66, 10)
      logo_(screen, 62, 0.8, 5, back)
      logo_(screen, 62, 0.8, 0, soft)
      items_(screen, view["items"], 0)
      return
    }
    screen.clear(night)
    sun_(screen, 256, 150, 0.3)
    var shade = Vec4.new(0.3, 0.07, 0.42, 1)
    palm_(screen, 40, 256, 150, 18, shade)
    palm_(screen, 472, 256, 150, -18, shade)
    palm_(screen, 100, 256, 86, -10, shade)
    palm_(screen, 412, 256, 86, 10, shade)
    screen.rect(0, 0, width, 38, Vec4.new(0.094, 0.031, 0.157, 1))
    left_(screen, __title, title, 14, middle_(__title, 0, 38), Vec4.white)
    var status = view["status"]
    if (status != null) {
      var font = __title.width(title) + __sum.width(status) > 460 ? __small : __sum
      right_(screen, font, status, 498, middle_(font, 0, 38), faint)
    }
    stripes_(screen, 38)
    var notes = view["notes"]
    if (notes != null) {
      var y = 62
      for (text in notes) {
        var font = __row.width(text) > 492 ? __sum : __row
        center_(screen, font, text, 256, middle_(font, y, 30), soft)
        y = y + 30
      }
    }
    var table = view["table"]
    if (table != null) table_(screen, table)
    items_(screen, view["items"], 0)
  }

  static table_(screen, table) {
    for (head in table[0]) {
      var r = head[2]
      screen.rect(r[0], r[1] + 17, r[2], 2, Palette.of(head[1]))
      center_(screen, __sum, head[0], r[0] + r[2] / 2, middle_(__sum, r[1], 18), Palette.of(head[1]))
    }
    for (cell in table[1]) {
      var r = cell[6]
      var x = r[0]
      var y = r[1]
      var w = r[2]
      var h = r[3]
      var base = Vec4.new(0.102, 0.043, 0.165, 1)
      round_(screen, x, y, w, h, 5, cell[4] ? pink : (cell[7] ? cyan : base))
      if (cell[7] && !cell[4]) round_(screen, x + 2, y + 2, w - 4, h - 4, 3, base)
      round_(screen, x + 4, y + 2, 34, h - 4, 4, Palette.of(cell[1]))
      center_(screen, __sum, cell[0], x + 21, middle_(__sum, y, h), ink)
      left_(screen, __sum, cell[2], x + 46, middle_(__sum, y, h), cell[4] ? Vec4.white : soft)
      if (cell[3] != "") right_(screen, __small, cell[3], x + w - 6, middle_(__small, y, h), cell[4] ? Vec4.white : (cell[5] || cell[7] ? cyan : faint))
    }
  }

  static items_(screen, items, drop) {
    for (item in items) {
      var label = item[0]
      if (label == null) continue
      var x = item[1]
      var y = item[2] - drop
      var w = item[3]
      var h = item[4]
      var focused = item[5]
      var off = item[6]
      var radius = (h / 2).floor - 1
      var edge = focused ? pink : Vec4.new(0.43, 0.235, 0.59, 1)
      if (off) edge = focused ? faint : Vec4.new(0.22, 0.16, 0.28, 1)
      round_(screen, x, y, w, h, radius, edge)
      if (!focused || off) round_(screen, x + 2, y + 2, w - 4, h - 4, radius - 2, Vec4.new(0.094, 0.031, 0.157, 1))
      var color = off ? Vec4.new(0.42, 0.37, 0.48, 1) : (focused ? Vec4.white : soft)
      var font = __row
      var room = item[7] ? w - 56 : w - 16
      if (font.width(label) > room) font = __sum
      if (font.width(label) > room) font = __small
      center_(screen, font, label, x + w / 2, middle_(font, y, h), color)
      if (item[7]) {
        center_(screen, __row, "<", x + 18, middle_(__row, y, h), color)
        center_(screen, __row, ">", x + w - 18, middle_(__row, y, h), color)
      }
    }
  }

  static score_(rolls) { Score.pending(rolls) ? "–" : "%(Score.total(rolls))" }

  static night { Vec4.new(0.055, 0.016, 0.1, 1) }

  static top_(screen, player, rolls, teams, played) {
    var tint = Palette.of(Teams.of(player, teams))
    var list = rolls[player]
    var frames = Score.frames(list)
    var frame = played ? frames.count : Score.currentFrame(list) + 1
    var ball = played ? frames[-1].count : Score.currentBall(list)
    screen.rect(0, 0, width, 66, Vec4.new(0.094, 0.031, 0.157, 1))
    var tag = Teams.tag(player, teams)
    var chip = (__tight.width(tag).ceil + 24).max(76)
    round_(screen, 9, 8, chip, 50, 8, tint)
    center_(screen, __tight, tag, 9 + chip / 2, middle_(__tight, 8, 50), ink)
    left_(screen, __tight, "FRAME %(frame)", chip + 22, middle_(__tight, 0, 66), soft)
    for (i in 1..ball.max(2)) {
      var cx = 268 + i * 33
      round_(screen, cx - 15, 18, 30, 30, 15, i == ball ? tint : Vec4.new(0.235, 0.157, 0.306, 1))
      center_(screen, __row, "%(i)", cx, middle_(__row, 0, 66), i == ball ? ink : faint)
    }
    var score = score_(list)
    right_(screen, __huge, score, 500, middle_(__huge, 0, 66), soft)
    var colors = [pink, purple, Vec4.new(0.2, 0.47, 1, 1), Vec4.new(0, 0.86, 1, 1)]
    for (i in 0...colors.count) screen.rect(0, 66 + i * 2, width, 2, colors[i])
  }

  static turn_(screen, player, rolls, teams, over, lit) {
    screen.clear(night)
    top_(screen, player, rolls, teams, false)
    if (over == null) {
      if (lit != null) grid_pins_(screen, lit)
      return
    }
    center_(screen, __title, over, 256, middle_(__title, 76, 26), cyan)
    if (lit != null) grid_pins_(screen, lit)
  }

  static prompt_(screen, choice, following) {
    var asking = Prompt.asking(choice)
    if (asking) {
      screen.rect(0, 176, 512, 80, back)
      screen.rect(0, 176, 512, 2, neon)
      center_(screen, __title, I18n.t("GIVE UP THE MATCH?"), 256, middle_(__title, 180, 36), soft)
    }
    var go = following == null ? I18n.t("CONTINUE") : I18n.t("CONTINUE · {0}", [following])
    var labels = asking ? [I18n.t("YES, GIVE UP"), I18n.t("NO")] : [I18n.t("GIVE UP"), go]
    var chosen = choice == Prompt.go || choice == Prompt.stay ? 1 : 0
    for (i in 0...2) pill_(screen, labels[i], pillAt(i)[0], chosen == i)
  }

  static party_(screen, text, over, tint, slide, big, note, lit, bottom) {
    var x = 256 - (slides_ - slide) * 170
    if (big) {
      var area = bottom - 74 - (note == null ? 0 : 36)
      faixa_(screen, 74 + (area * 0.71).floor)
      if (over == null) {
        chrome_(screen, text, x, 74, area)
      } else {
        var top = 74 + ((area - 148) / 2).floor.max(0)
        center_(screen, __tight, over, x, middle_(__tight, top, 42), tint)
        chrome_(screen, text, x, top + 42, area < 148 ? area - 42 : 106)
      }
      if (note != null) {
        var span = __title.width(note).ceil + 28
        screen.rect(256 - (span / 2).floor, bottom - 36, span, 32, back)
        center_(screen, __title, note, 256, middle_(__title, bottom - 36, 32), soft)
      }
      return
    }
    if (text == null) {
      if (lit == null) return
      grid_pins_(screen, lit)
      return
    }
    if (lit != null) {
      center_(screen, __huge, text, x - 140, middle_(__huge, 110, 80), soft)
      grid_pins_(screen, lit)
      return
    }
    var font = __big.width(text) > 490 ? __huge : __big
    center_(screen, font, text, x, middle_(font, 74, note == null ? bottom - 74 : bottom - 114), soft)
    if (note != null) center_(screen, __title, note, 256, bottom - 40, neon)
  }

  static round_(screen, x, y, w, h, radius, color) {
    screen.rect(x, y + radius, w, h - radius * 2, color)
    var i = 0
    while (i < radius) {
      var dy = radius - i - 0.5
      var cut = radius - (radius * radius - dy * dy).max(0).sqrt.round
      screen.rect(x + cut, y + i, w - cut * 2, 1, color)
      screen.rect(x + cut, y + h - 1 - i, w - cut * 2, 1, color)
      i = i + 1
    }
  }

  static pillAt(index) { [62 + index * 208, 218, 180, 32] }

  static pill_(screen, label, x, focused) {
    round_(screen, x, 218, 180, 32, 15, focused ? pink : Vec4.new(0.43, 0.235, 0.59, 1))
    if (!focused) round_(screen, x + 2, 220, 176, 28, 13, Vec4.new(0.094, 0.031, 0.157, 1))
    center_(screen, __sum, label, x + 90, middle_(__sum, 218, 32), focused ? Vec4.white : faint)
  }

  static stripes_(screen, y) {
    var colors = [pink, purple, Vec4.new(0.2, 0.47, 1, 1), cyan]
    for (i in 0...colors.count) screen.rect(0, y + i * 2, width, 2, colors[i])
  }

  static header_(screen, result, player, rolls, teams) {
    var over = result == "over"
    screen.rect(0, 0, width, 38, Vec4.new(0.094, 0.031, 0.157, 1))
    var title = I18n.t("SCORES")
    if (over) {
      var winners = Teams.winners(rolls, teams)
      title = I18n.t("GAME OVER")
      if (rolls.count > 1) title = winners.count > 1 ? I18n.t("TIE") : I18n.t("{0} WINS!", [Stakes.name(teams, winners[0])])
    }
    left_(screen, __title, title, 14, middle_(__title, 0, 38), Vec4.white)
    if (teams > 0) {
      var x = 498
      for (i in 0...teams) {
        var team = teams - 1 - i
        var text = "%(Teams.name(team))  %(Teams.total(rolls, teams, team))"
        right_(screen, __row, text, x, middle_(__row, 0, 38), Palette.of(team))
        x = x - __row.width(text).ceil - 22
      }
    } else {
      var right = over ? I18n.t("GAME OVER") : I18n.t("FRAME {0} of 10", [Score.shownFrame(rolls[player], true)])
      if (over && rolls.count == 1) right = ""
      right_(screen, __small, right, 498, middle_(__small, 0, 38), faint)
    }
    stripes_(screen, 38)
  }

  static board_(screen, result, player, rolls, teams, focus, online) {
    var over = result == "over"
    screen.clear(night)
    header_(screen, result, player, rolls, teams)
    var at = over ? -1 : Score.shownFrame(rolls[player], true) - 1
    for (f in 0...10) center_(screen, __small, "%(f + 1)", 68 + f * 38, 44, f == at ? pink : Vec4.new(0.51, 0.45, 0.61, 1))
    var order = over ? Teams.ranking(rolls, teams) : Teams.order(rolls.count, teams)
    var gap = teams > 0 ? 3 : 0
    var space = teams > 0 ? (teams - 1) * gap : 0
    var y = 64 + (((Tuning.players - rolls.count) * 25 - space) / 2).floor.max(0)
    var previous = -1
    for (i in order) {
      var team = Teams.of(i, teams)
      if (teams > 0 && previous >= 0 && team != previous) {
        screen.rect(8, y - 1, 496, 2, neon)
        y = y + gap
      }
      previous = team
      var current = i == player && !over
      var tint = Palette.of(team)
      round_(screen, 6, y, 500, 23, 6, current ? Vec4.new(0.204, 0.07, 0.298, 1) : Vec4.new(0.102, 0.043, 0.165, 1))
      round_(screen, 9, y + 3, 38, 17, 4, tint)
      var tag = Teams.tag(i, teams)
      var chip = __sum.width(tag) > 36 ? __small : __sum
      center_(screen, chip, tag, 28, middle_(chip, y, 23), ink)
      var marks = Score.marks(rolls[i])
      for (f in 0...10) {
        var x = 49 + f * 38
        if (current && f == at) {
          round_(screen, x + 1, y + 1, 36, 21, 5, tint)
          round_(screen, x + 3, y + 3, 32, 17, 3, Vec4.new(0.149, 0.07, 0.227, 1))
        } else {
          round_(screen, x + 1, y + 2, 36, 19, 4, Vec4.new(0.149, 0.07, 0.227, 1))
        }
        if (f < marks.count) {
          var text = marks[f].join(f == 9 ? "" : " ")
          var font = __sum.width(text) > 34 ? __small : __sum
          var color = marks[f].contains("X") ? pink : (marks[f].contains("/") ? cyan : soft)
          center_(screen, font, text, x + 19, middle_(font, y, 23), color)
        }
      }
      right_(screen, __row, score_(rolls[i]), 500, middle_(__row, y, 23), soft)
      y = y + 25
    }
    if (over && focus >= 0) {
      if (online) {
        pill_(screen, I18n.t("BACK TO ROOM"), pillAt(1)[0], true)
      } else {
        pill_(screen, I18n.t("MENU"), pillAt(0)[0], focus == 1)
        pill_(screen, I18n.t("PLAY AGAIN"), pillAt(1)[0], focus == 0)
      }
    }
  }
}
