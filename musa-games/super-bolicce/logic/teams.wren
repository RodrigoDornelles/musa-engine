import "logic/score" for Score

class Teams {
  static modes {
    if (__modes == null) __modes = [0, 2, 3]
    return __modes
  }
  static label(teams) { teams == 0 ? I18n.t("INDIVIDUAL") : I18n.t("{0} TEAMS", [teams]) }
  static name(team) {
    if (__names == null) __names = ["A", "B", "C"]
    return __names[team]
  }

  static allowed(teams) {
    if (teams == 2) return [2, 4, 6]
    if (teams == 3) return [6]
    return [1, 2, 3, 4, 5, 6]
  }

  static step(teams, players, move) {
    var list = allowed(teams)
    var at = list.indexOf(players)
    return list[(at + move + list.count) % list.count]
  }

  static fit(teams, players) {
    for (count in allowed(teams)) {
      if (count >= players) return count
    }
    return allowed(teams)[-1]
  }

  static tag(player, teams) {
    if (__tags == null) __tags = {}
    var key = teams * 100 + player
    if (!__tags.containsKey(key)) __tags[key] = teams == 0 ? I18n.t("P{0}", [number(player) + 1]) : I18n.t("{0}-P{1}", [name(of(player, teams)), number(player) + 1])
    return __tags[key]
  }

  static forget() { __tags = null }

  static numbers_ { __numbers }

  static number(player) { __numbers == null || player >= __numbers.count ? player : __numbers[player] }

  static numbers=(list) {
    __numbers = list
    __tags = null
  }

  static of(player, teams) { teams == 0 ? player : player % teams }

  static members(players, teams, team) { (0...players).where {|i| of(i, teams) == team }.toList }

  static total(rolls, teams, team) {
    var sum = 0
    for (i in members(rolls.count, teams, team)) sum = sum + Score.total(rolls[i])
    return sum
  }

  static order(players, teams) {
    if (teams == 0) return (0...players).toList
    var out = []
    for (team in 0...teams) out.addAll(members(players, teams, team))
    return out
  }

  static sorted_(list, score) {
    var out = []
    for (item in list) {
      var at = 0
      while (at < out.count && score.call(out[at]) >= score.call(item)) at = at + 1
      out.insert(at, item)
    }
    return out
  }

  static ranking(rolls, teams) {
    var own = Fn.new {|i| Score.total(rolls[i]) }
    if (teams == 0) return sorted_((0...rolls.count).toList, own)
    var out = []
    for (team in sorted_((0...teams).toList, Fn.new {|t| total(rolls, teams, t) })) out.addAll(sorted_(members(rolls.count, teams, team), own))
    return out
  }

  static winners(rolls, teams) {
    var count = teams == 0 ? rolls.count : teams
    var best = -1
    var out = []
    for (side in 0...count) {
      var points = total(rolls, teams, side)
      if (points > best) {
        best = points
        out = [side]
      } else if (points == best) {
        out.add(side)
      }
    }
    return out
  }
}
