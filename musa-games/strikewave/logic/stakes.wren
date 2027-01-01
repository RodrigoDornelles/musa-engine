import "logic/score" for Score
import "logic/teams" for Teams

class Stakes {
  static close { 20 }

  static title(streak) {
    if (streak == 2) return "DOUBLE!"
    if (streak == 3) return "TURKEY!"
    if (streak > 3) return I18n.t("{0} IN A ROW!", [streak])
    return "STRIKE!"
  }

  static run(streak) {
    if (streak < 2) return null
    if (streak >= 12) return "PERFECT GAME"
    if (streak > 6) return I18n.t("{0} IN A ROW", [streak])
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

  static name(teams, side) { teams == 0 ? I18n.t("P{0}", [Teams.number(side) + 1]) : I18n.t("TEAM {0}", [Teams.name(side)]) }

  static pick_(turn, phrases) { I18n.t(phrases[turn % phrases.count]) }
  static pick_(turn, phrases, args) { I18n.t(phrases[turn % phrases.count], args) }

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
        parts.add(pick_(turn, ["ALREADY WON", "START CELEBRATING"]))
      } else if (sum_(all, teams, side, high) < best) {
        settled = true
        parts.add(pick_(turn, ["NOW IT'S FOR HONOR", "JUST FOR FUN NOW"]))
      } else if (best > 0 && mine <= best) {
        var flip = flip_(list, turn, mine, best)
        if (flip != null) parts.add(flip)
      }
    }
    var whole = fresh(list)
    var pins = standing(list)
    if (!whole && pins == 1) parts.add(pick_(turn, ["1 PIN LEFT FOR THE SPARE", "ONE PIN TO SPARE", "SPARE IS 1 PIN AWAY"]))
    var streak = whole ? Score.streak(list) : 0
    if (streak == 1) parts.add(pick_(turn, ["DOUBLE ON THE LINE", "ONE MORE FOR A DOUBLE"]))
    if (streak == 2) parts.add(pick_(turn, ["TURKEY ON THE LINE", "TURKEY IN SIGHT"]))
    if (streak > 2) parts.add(pick_(turn, ["STRIKE {0} IN A ROW ON THE LINE", "{1} IN A ROW. ONE MORE?"], [streak + 1, streak]))
    var blanks = blanks_(list)
    if (blanks >= 2) parts.add(pick_(turn, ["{0} EMPTY BALLS", "THE PINS SAY THANKS", "TIME TO WAKE UP"], [blanks]))
    if (rival != null && !settled) {
      if (Score.currentFrame(list) == 9 && (mine - best).abs <= close) parts.add(pick_(turn, ["MOMENT OF TRUTH", "LAST FRAME: ALL OR NOTHING"]))
      if (best > 0 || mine - best > close) parts.add(standing_(turn, teams, side, rival, mine - best))
    }
    return parts.take(3).toList
  }

  static flip_(list, turn, mine, best) {
    var pins = needed(list, mine, best)
    if (pins == null) return null
    if (pins == 1 && mine == best) return pick_(turn, ["1 PIN BREAKS THE TIE", "ONE PIN DECIDES"])
    if (pins == 1) return pick_(turn, ["1 PIN TURNS THE GAME", "ONE PIN AND YOU PASS", "JUST 1 PIN TO TURN IT"])
    if (pins == standing(list)) {
      if (fresh(list)) return pick_(turn, ["A STRIKE TURNS THE GAME", "ONLY A STRIKE TURNS IT", "STRIKE TAKES THE LEAD"])
      return pick_(turn, ["A SPARE PUTS YOU AHEAD", "THE SPARE TURNS THE GAME", "CLOSE THE SPARE AND PASS"])
    }
    return pick_(turn, ["{0} PINS TURN THE GAME", "{0} PINS TO TURN IT", "DROP {0} AND PASS"], [pins])
  }

  static standing_(turn, teams, side, rival, gap) {
    var other = name(teams, rival)
    if (gap < 0) return pick_(turn, ["{0} BEHIND {1}", "{1} AHEAD BY {0}"], [-gap, other])
    if (gap == 0) return pick_(turn, ["TIED WITH {0}", "ALL SQUARE WITH {0}"], [other])
    if (gap <= close) return pick_(turn, ["{1} CLOSE BEHIND  +{0}", "{1} ON YOUR TAIL  +{0}"], [gap, other])
    return pick_(turn, ["{1} LEADS BY {0}", "{1} RUNNING AWAY  +{0}"], [gap, name(teams, side)])
  }
}
