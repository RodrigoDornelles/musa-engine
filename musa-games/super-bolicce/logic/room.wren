class Room {
  static seats { 6 }
  static modes { [0, 2, 3] }
  static modesFor(players) { modes.where {|teams| teams == 0 || (players >= teams && players % teams == 0) }.toList }

  construct new() {
    _teams = 0
    _members = []
  }

  teams { _teams }
  members { _members }
  count { _members.count }

  find(client) {
    for (member in _members) {
      if (member[0] == client) return member
    }
    return null
  }

  size(team) { _members.where {|member| member[1] == team }.count }

  smallest_() {
    var best = 0
    for (team in 1..._teams) {
      if (size(team) < size(best)) best = team
    }
    return best
  }

  sync(clients) {
    var changed = false
    var i = 0
    while (i < _members.count) {
      if (clients.contains(_members[i][0])) {
        i = i + 1
      } else {
        _members.removeAt(i)
        changed = true
      }
    }
    for (client in clients) {
      if (find(client) != null || _members.count >= Room.seats) continue
      _members.add([client, _teams == 0 ? Room.seats + _members.count : smallest_(), false])
      changed = true
    }
    if (changed) rebalance_()
    return changed
  }

  rebalance_() {
    if (_teams == 0) {
      var ranked = colors_
      for (i in 0...ranked.count) ranked[i][1] = i
      return
    }
    if (count % _teams != 0) return
    var share = count / _teams
    for (team in 0..._teams) {
      while (size(team) > share) {
        var moved = _members.where {|member| member[1] == team }.toList[-1]
        moved[1] = smallest_()
        moved[2] = false
      }
    }
  }

  teams=(value) {
    _teams = value
    for (i in 0..._members.count) {
      _members[i][1] = value == 0 ? i : i % value
      _members[i][2] = false
    }
  }

  toggle(client) {
    var member = find(client)
    if (member != null) member[2] = !member[2]
  }

  exchange(first, second) {
    var a = find(first)
    var b = find(second)
    if (a == null || b == null || a[1] == b[1]) return false
    var side = a[1]
    a[1] = b[1]
    b[1] = side
    a[2] = false
    b[2] = false
    return true
  }

  numbers(seats) { seats.map {|m| _members.indexOf(m) }.toList }

  unready() {
    for (member in _members) member[2] = false
  }

  balanced {
    if (_teams == 0) return true
    for (team in 0..._teams) {
      if (size(team) == 0 || size(team) != size(0)) return false
    }
    return true
  }

  ready { _members.all {|member| member[0] == 0 || member[2] } }
  canStart { count >= 2 && balanced && ready }

  colors_ {
    var out = []
    for (member in _members) {
      var at = 0
      while (at < out.count && out[at][1] <= member[1]) at = at + 1
      out.insert(at, member)
    }
    return out
  }

  colors(seats) { _teams == 0 ? seats.map {|m| m[1] }.toList : null }

  order {
    if (_teams == 0) return _members.toList
    var sides = []
    for (team in 0..._teams) sides.add(_members.where {|member| member[1] == team }.toList)
    var out = []
    for (i in 0...sides[0].count) {
      for (side in sides) out.add(side[i])
    }
    return out
  }

  encode() { "%(_teams) " + _members.map {|m| "%(m[0]):%(m[1]):%(m[2] ? 1 : 0)" }.join(",") }

  decode(teams, list) {
    _teams = Num.fromString(teams)
    _members = []
    for (entry in list.split(",")) {
      var part = entry.split(":")
      _members.add([Num.fromString(part[0]), Num.fromString(part[1]), part[2] == "1"])
    }
  }
}
