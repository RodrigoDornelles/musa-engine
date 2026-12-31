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

  static partyTicks(streak) { streak < 2 ? 80 : (streak == 2 ? 110 : 150) }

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

  static floorOf_(all, teams, side) {
    if (teams == 0) return floor(all[side])
    var sum = 0
    for (i in Teams.members(all.count, teams, side)) sum = sum + floor(all[i])
    return sum
  }

  static name(teams, side) { teams == 0 ? "J%(side + 1)" : "TIME %(Teams.name(side))" }

  static line(all, teams, player) {
    var list = all[player]
    if (Score.done(list)) return ""
    var sides = teams == 0 ? all.count : teams
    var side = Teams.of(player, teams)
    var mine = Teams.total(all, teams, side)
    var best = -1
    var rival = null
    for (other in 0...sides) {
      if (other == side) continue
      var points = Teams.total(all, teams, other)
      if (points > best) {
        best = points
        rival = other
      }
    }
    var parts = []
    var whole = fresh(list)
    if (whole && rival != null && mine < best) {
      var after = floorOf_(all, teams, side) - floor(list) + floor(list + [10])
      if (after > floorOf_(all, teams, rival)) parts.add("STRIKE VIRA O JOGO")
    }
    var streak = whole ? Score.streak(list) : 0
    if (streak == 1) parts.add("VALE O DOUBLE")
    if (streak == 2) parts.add("VALE O TURKEY")
    if (streak > 2) parts.add("VALE O %(streak + 1)º SEGUIDO")
    if (rival != null && (mine > 0 || best > 0)) parts.add(standing_(teams, side, rival, mine - best))
    return parts.join("  ·  ")
  }

  static standing_(teams, side, rival, gap) {
    if (gap < 0) return "%(-gap) ATRÁS DE %(name(teams, rival))"
    if (gap == 0) return "EMPATADO COM %(name(teams, rival))"
    if (gap <= close) return "%(name(teams, rival)) NA COLA  +%(gap)"
    return "%(name(teams, side)) LIDERA POR %(gap)"
  }
}
