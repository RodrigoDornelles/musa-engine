import "config/fonts" for Fonts
import "models/logo" for Logo
import "logic/score" for Score
import "logic/teams" for Teams
import "scene/palette" for Palette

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
    }
    return __canvas
  }

  static build() {
    var up = Vec3.new(0, 1, 0)
    var positions = [Vec3.new(halfWidth, bottom, z), Vec3.new(-halfWidth, bottom, z), Vec3.new(-halfWidth, top, z), Vec3.new(halfWidth, top, z)]
    var uvs = [Vec2.new(0, 1), Vec2.new(1, 1), Vec2.new(1, 0), Vec2.new(0, 0)]
    var model = Model.mesh(positions, [0, 1, 2, 0, 2, 3], Vec4.white, [up, up, up, up], uvs)
    model.texture = canvas.texture
    __painted = false
    return model
  }

  static neon { Vec4.new(0.87, 0.02, 1.0, 1) }
  static soft { Vec4.new(0.95, 0.92, 0.97, 1) }
  static dim { Vec4.new(0.6, 0.57, 0.66, 1) }
  static back { Vec4.new(0.035, 0.02, 0.05, 1) }
  static line { Vec4.new(0.34, 0.05, 0.42, 1) }

  static label_(result) {
    if (result == null) return ""
    if (result == "strike") return "STRIKE!"
    if (result == "spare") return "SPARE!"
    if (result == "miss") return "NADA"
    return result == "1" ? "1 PINO" : "%(result) PINOS"
  }

  static paint(result, tick, player, data) {
    var big = result == "strike" || result == "spare"
    var party = result != null && result != "over" && tick < 80
    var step = party && big ? (tick / 8).floor : 0
    var menu = player == null
    var first = menu ? data[0] : Score.signature(data[0])
    var second = data[1]
    var third = data[2]
    var fourth = menu ? data[3] : null
    if (__painted && __result == result && __party == party && __step == step && __player == player &&
        __first == first && __second == second && __third == third && __fourth == fourth) return
    __painted = true
    __result = result
    __party = party
    __step = step
    __player = player
    __first = first
    __second = second
    __third = third
    __fourth = fourth
    var screen = canvas
    if (menu) {
      menu_(screen, data)
    } else if (party) {
      party_(screen, result, step, big, result == "strike" && Score.again(data[0][player]))
    } else {
      board_(screen, result, player, data[0], data[1], data[2])
    }
  }

  static left_(screen, font, text, x, y, color) { screen.text(font, text, x, y, color) }
  static right_(screen, font, text, x, y, color) { screen.text(font, text, (x - font.width(text)).floor, y, color) }
  static center_(screen, font, text, x, y, color) { screen.text(font, text, (x - font.width(text) / 2).floor, y, color) }
  static middle_(font, y, h) { y + ((h - font.lineHeight) / 2).floor }

  static row_(screen, label, y, h, focused) {
    screen.rect(56, y, 400, h - 4, focused ? neon : line)
    screen.rect(58, y + 2, 396, h - 8, focused ? Vec4.new(0.5, 0.02, 0.6, 1) : back)
    center_(screen, __title, label, 256, middle_(__title, y, h - 4), focused ? soft : dim)
  }

  static menu_(screen, data) {
    var focus = data[0]
    var teams = data[1]
    var players = data[2]
    var quality = data[3]
    screen.clear(back)
    for (r in Logo.rects) screen.rect(256 + (r[0] - 160) * 0.42, 24 + (r[1] - 100) * 0.42, r[2] * 0.42, r[3] * 0.42, neon)
    var items = ["JOGAR", "MODO    %(Teams.label(teams))", "JOGADORES    %(players)", "GRÁFICOS    %(quality)"]
    for (i in 0...items.count) {
      var text = focus == i && i > 0 ? "<  %(items[i])  >" : items[i]
      row_(screen, text, 50 + i * 42, 42, focus == i)
    }
    var parts = []
    for (side in 0...(teams == 0 ? players : teams)) {
      var names = "J%(side + 1)"
      if (teams > 0) names = "%(Teams.name(side)): " + Teams.members(players, teams, side).map {|i| "J%(i + 1)" }.join(" ")
      parts.add(names)
    }
    var gap = teams == 0 ? 22 : 36
    var width = -gap
    for (part in parts) width = width + __sum.width(part) + gap
    var x = 256 - (width / 2).floor
    for (side in 0...parts.count) {
      left_(screen, __sum, parts[side], x, 224, Palette.of(side))
      x = x + __sum.width(parts[side]) + gap
    }
  }

  static party_(screen, result, step, big, again) {
    var flash = big && step < 6 && step % 2 == 1
    screen.clear(flash ? neon : back)
    var text = label_(result)
    var color = result == "strike" && !flash && step % 4 >= 2 ? neon : soft
    screen.text(__big, text, ((width - __big.width(text)) / 2).floor, middle_(__big, 0, height), color)
    if (again) center_(screen, __title, "JOGA DE NOVO", 256, 190, soft)
    if (big) {
      var edge = flash ? soft : neon
      for (i in 0...33) {
        var x = i * 16 + step * 4 % 16 - 16
        screen.rect(x, 8, 8, 8, edge)
        screen.rect(width - x - 8, height - 16, 8, 8, edge)
      }
    }
  }

  static header_(screen, result, player, rolls, teams) {
    if (result == "over") {
      var winners = Teams.winners(rolls, teams)
      var text = "FIM DE JOGO"
      if (rolls.count > 1) {
        if (winners.count > 1) {
          text = "EMPATE"
        } else {
          text = teams == 0 ? "VENCEU J%(winners[0] + 1)" : "VENCEU O TIME %(Teams.name(winners[0]))"
        }
      }
      var tint = rolls.count > 1 && winners.count == 1 ? Palette.of(winners[0]) : soft
      center_(screen, __title, text, 256, 2, tint)
      return
    }
    if (teams > 0) {
      var w = 512 / teams
      for (team in 0...teams) {
        if (team == Teams.of(player, teams)) screen.rect(team * w + 4, 2, w - 8, 32, Palette.scale(team, 0.25))
        center_(screen, __title, "TIME %(Teams.name(team))  %(Teams.total(rolls, teams, team))", team * w + w / 2, 2, Palette.of(team))
      }
      return
    }
    left_(screen, __title, "J%(player + 1)", 14, 2, Palette.of(player))
    if (result == null) {
      for (r in Logo.rects) screen.rect(256 + (r[0] - 160) * 0.34, 18 + (r[1] - 100) * 0.34, r[2] * 0.34, r[3] * 0.34, neon)
    } else {
      var again = result == "strike" && Score.again(rolls[player])
      center_(screen, __title, again ? "STRIKE! DE NOVO" : label_(result), 256, 2, neon)
    }
    if (result != "strike" || !Score.again(rolls[player])) right_(screen, __title, "FRAME %(Score.shownFrame(rolls[player], result != null))", 504, 2, dim)
  }

  static board_(screen, result, player, rolls, teams, focus) {
    var over = result == "over"
    screen.clear(back)
    header_(screen, result, player, rolls, teams)
    screen.rect(0, 36, 512, 2, neon)
    var order = Teams.order(rolls.count, teams)
    var area = over ? 176 : 214
    var h = (area / rolls.count).floor.min(72)
    var tall = h >= 50
    var y = 40
    var previous = -1
    for (i in order) {
      var team = Teams.of(i, teams)
      if (teams > 0 && previous >= 0 && team != previous) screen.rect(0, y - 2, 512, 2, neon)
      previous = team
      var current = i == player && !over
      var tint = Palette.of(team)
      if (current) screen.rect(0, y, 512, h - 2, Palette.scale(team, 0.25))
      screen.rect(0, y, 4, h - 2, tint)
      var name = teams == 0 ? "J%(i + 1)" : "%(Teams.name(team))-J%(i + 1)"
      var marks = Score.marks(rolls[i])
      var totals = Score.cumulative(rolls[i])
      var markY = tall ? y + 4 : middle_(__row, y, h - 2)
      left_(screen, __row, name, 7, middle_(__row, y, h - 2), tint)
      var x = 70
      for (f in 0...10) {
        var w = f == 9 ? 58 : 36
        screen.rect(x, y, 1, h - 2, line)
        if (f < marks.count) {
          var text = marks[f].join(" ")
          var font = __row
          if (font.width(text) > w - 3) font = __sum
          if (font.width(text) > w - 3) font = __small
          center_(screen, font, text, x + w / 2 + 1, font == __row ? markY : markY + 3, soft)
        }
        if (tall && totals[f] != null) center_(screen, __small, "%(totals[f])", x + w / 2 + 1, y + h - 26, dim)
        x = x + w
      }
      screen.rect(x, y, 1, h - 2, line)
      right_(screen, __title, "%(Score.total(rolls[i]))", 508, middle_(__title, y, h - 2), current ? tint : soft)
      screen.rect(0, y + h - 2, 512, 1, line)
      y = y + h
    }
    if (over && focus >= 0) {
      var labels = ["JOGAR DE NOVO", "MENU"]
      for (i in 0...2) {
        var x = 20 + i * 246
        screen.rect(x, 218, 226, 36, focus == i ? neon : line)
        screen.rect(x + 2, 220, 222, 32, focus == i ? Vec4.new(0.5, 0.02, 0.6, 1) : back)
        center_(screen, __row, labels[i], x + 113, middle_(__row, 218, 36), focus == i ? soft : dim)
      }
    }
  }
}
