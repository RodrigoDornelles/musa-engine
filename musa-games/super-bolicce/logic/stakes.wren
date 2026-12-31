import "logic/score" for Score
import "logic/teams" for Teams

class Stakes {
  static close { 20 }

  static title(streak) {
    if (streak == 2) return "DOUBLE!"
    if (streak == 3) return "TURKEY!"
    if (streak > 3) return "%(streak) SEGUIDOS!"
    return "STRIKE!"
  }

  static run(streak) {
    if (streak < 2) return null
    if (streak > 6) return "%(streak) SEGUIDOS"
    return ["DOUBLE", "TURKEY", "HAMBONE", "FIVE-BAGGER", "SIX PACK"][streak - 2]
  }

  static broken(rolls) { rolls.count > 0 && Score.streak(rolls) == 0 && Score.streak(rolls[0...-1]) >= 2 }

  static last(rolls) { Score.currentFrame(rolls) == 9 && Score.currentBall(rolls) == 3 }

  static fresh(rolls) {
    var list = Score.frames(rolls)
    var index = Score.currentFrame(rolls)
    if (index >= list.count) return true
    var frame = list[index]
    if (index < 9) return false
    if (frame.count == 1) return frame[0] == 10
    if (frame.count != 2) return false
    if (frame[0] == 10) return frame[1] == 10
    return frame[0] + frame[1] == 10
  }

  static floor(rolls) {
    var list = rolls[0..-1]
    for (i in 0...2) {
      if (!Score.done(list)) list.add(0)
    }
    return Score.total(list)
  }

  static ceiling(rolls) {
    var list = rolls[0..-1]
    while (!Score.done(list)) list.add(standing(list))
    return Score.total(list)
  }

  static standing(rolls) { fresh(rolls) ? 10 : 10 - rolls[-1] }

  static sum_(all, teams, side, score) {
    if (teams == 0) return score.call(all[side])
    var sum = 0
    for (i in Teams.members(all.count, teams, side)) sum = sum + score.call(all[i])
    return sum
  }

  static needed(list, mine, target) {
    var base = mine - floor(list)
    for (pins in 1..standing(list)) {
      if (base + floor(list + [pins]) > target) return pins
    }
    return null
  }

  static name(teams, side) { teams == 0 ? "J%(side + 1)" : "TIME %(Teams.name(side))" }

  static pick_(turn, phrases) { phrases[turn % phrases.count] }

  static blanks_(rolls) {
    var count = 0
    while (count < rolls.count && rolls[rolls.count - 1 - count] == 0) count = count + 1
    return count
  }

  static line(all, teams, player) { lines(all, teams, player).join("  ·  ") }

  static lines(all, teams, player) {
    var list = all[player]
    var parts = []
    if (Score.done(list)) return parts
    var turn = all.reduce(0) {|sum, rolls| sum + rolls.count }
    var sides = teams == 0 ? all.count : teams
    var side = Teams.of(player, teams)
    var low = Fn.new {|rolls| floor(rolls) }
    var high = Fn.new {|rolls| ceiling(rolls) }
    var mine = sum_(all, teams, side, low)
    var rival = null
    var best = -1
    var reach = -1
    for (other in 0...sides) {
      if (other == side) continue
      var points = sum_(all, teams, other, low)
      reach = reach.max(sum_(all, teams, other, high))
      if (points > best) {
        best = points
        rival = other
      }
    }
    var settled = false
    if (rival != null) {
      if (mine > reach) {
        settled = true
        parts.add(pick_(turn, ["JÁ ESTÁ GANHO", "PODE COMEMORAR"]))
      } else if (sum_(all, teams, side, high) < best) {
        settled = true
        parts.add(pick_(turn, ["AGORA É PELA HONRA", "SÓ PELA DIVERSÃO"]))
      } else if (best > 0 && mine <= best) {
        var flip = flip_(list, turn, mine, best)
        if (flip != null) parts.add(flip)
      }
    }
    var whole = fresh(list)
    var pins = standing(list)
    if (!whole) {
      var phrases = pins == 1 ? ["FALTA 1 PINO PRO SPARE", "UM PINO PRO SPARE", "SPARE A 1 PINO"] : ["FALTAM %(pins) PINOS PRO SPARE", "%(pins) PINOS PRO SPARE"]
      parts.add(pick_(turn, phrases))
    }
    var streak = whole ? Score.streak(list) : 0
    if (streak == 1) parts.add(pick_(turn, ["VALE O DOUBLE", "OUTRO E É DOUBLE"]))
    if (streak == 2) parts.add(pick_(turn, ["VALE O TURKEY", "TURKEY À VISTA"]))
    if (streak > 2) parts.add(pick_(turn, ["VALE O %(streak + 1)º SEGUIDO", "%(streak) SEGUIDOS. MAIS UM?"]))
    var blanks = blanks_(list)
    if (blanks >= 2) parts.add(pick_(turn, ["%(blanks) BOLAS EM BRANCO", "OS PINOS AGRADECEM", "HORA DE ACORDAR"]))
    if (rival != null && !settled) {
      if (Score.currentFrame(list) == 9 && (mine - best).abs <= close) parts.add(pick_(turn, ["HORA DA VERDADE", "ÚLTIMO FRAME: VALE TUDO"]))
      if (mine > 0 || best > 0) parts.add(standing_(turn, teams, side, rival, mine - best))
    }
    return parts.take(3).toList
  }

  static flip_(list, turn, mine, best) {
    var pins = needed(list, mine, best)
    if (pins == null) return null
    if (pins == 1 && mine == best) return pick_(turn, ["1 PINO DESEMPATA", "UM PINO DECIDE"])
    if (pins == 1) return pick_(turn, ["1 PINO VIRA O JOGO", "UM PINO E VOCÊ PASSA", "SÓ 1 PINO PRA VIRAR"])
    if (pins == standing(list)) {
      if (fresh(list)) return pick_(turn, ["STRIKE VIRA O JOGO", "SÓ O STRIKE VIRA", "STRIKE PASSA NA FRENTE"])
      return pick_(turn, ["SPARE TE COLOCA NA FRENTE", "O SPARE VIRA O JOGO", "FECHA O SPARE E PASSA"])
    }
    return pick_(turn, ["%(pins) PINOS VIRAM O JOGO", "%(pins) PINOS PRA VIRAR", "DERRUBE %(pins) E PASSE"])
  }

  static standing_(turn, teams, side, rival, gap) {
    var other = name(teams, rival)
    if (gap < 0) return pick_(turn, ["%(-gap) ATRÁS DE %(other)", "%(other) NA FRENTE POR %(-gap)"])
    if (gap == 0) return pick_(turn, ["EMPATADO COM %(other)", "TUDO IGUAL COM %(other)"])
    if (gap <= close) return pick_(turn, ["%(other) NA COLA  +%(gap)", "%(other) NA SUA COLA  +%(gap)"])
    return pick_(turn, ["%(name(teams, side)) LIDERA POR %(gap)", "%(name(teams, side)) SOBRANDO  +%(gap)"])
  }
}
