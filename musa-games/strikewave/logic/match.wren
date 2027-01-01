import "config/tuning" for Tuning
import "logic/bars" for Bars
import "logic/score" for Score
import "logic/split" for Split
import "logic/leave" for Leave
import "config/dimensions" for Dimensions

class Turn {
  static prepare { 0 }
  static position { 1 }
  static angle { 2 }
  static force { 3 }
  static spin { 4 }
  static rolling { 5 }
  static settling { 6 }
  static scoring { 7 }
  static over { 8 }
}

class Match {
  construct new(table, players, teams) {
    _table = table
    _teams = teams
    _rolls = []
    for (i in 0...players) _rolls.add([])
    restart()
  }

  state { _state }
  feed(value) { _fed = value }
  remote=(value) { _remote = value }
  verdict=(value) { _verdict = value }
  standingMask {
    var out = 0
    for (i in 0...10) {
      if (_standing[i]) out = out | (1 << i)
    }
    return out
  }
  player { _player }
  players { _rolls.count }
  teams { _teams }
  allRolls { _rolls }
  rolls(player) { _rolls[player] }
  result { _result }
  gutter { _gutter }
  split { _split }
  leave { _leave }
  opening { _result == "spare" ? (_guttered ? "WOMBAT" : (_blank ? "HARD" : null)) : null }
  fieldGoal { _field }
  fresh { _fresh }

  pinMask {
    var live = _state == Turn.rolling || _state == Turn.settling
    var out = 0
    for (i in 0...10) {
      if (_standing[i] && !(live && _table.fallen(i))) out = out | (1 << i)
    }
    return out
  }

  movingMask {
    var out = 0
    if (_state != Turn.rolling && _state != Turn.settling && _state != Turn.scoring) return out
    for (i in 0...10) {
      if (_standing[i] && !_table.fallen(i) && _table.moving(i)) out = out | (1 << i)
    }
    return out
  }

  changed { _changed }
  partyTick { _t - _partyAt }
  waiting { (_state == Turn.scoring || _state == Turn.over) && partyTick < 0 }
  ready { _state == Turn.scoring && partyTick >= lockTicks }
  prompting { _state == Turn.scoring && partyTick >= partyTicks }
  big_ { _result == "strike" || _result == "spare" }
  converted_ { _result == "spare" && _split != null }

  partyTicks {
    if (converted_) return Tuning.strikeParty
    if (_result == "spare") return Tuning.spareParty
    if (_result != "strike") return Tuning.plainParty
    return _streak < 2 ? Tuning.strikeParty : (_streak == 2 ? Tuning.doubleParty : Tuning.turkeyParty)
  }

  lockTicks {
    if (_result == "strike" || converted_) return Tuning.strikeLock
    return _result == "spare" ? Tuning.spareLock : Tuning.okTicks
  }
  finished { _state == Turn.over && partyTick >= Tuning.overTicks }
  celebrating { _state == Turn.over && !_skipped && partyTick < Tuning.ceremonyTicks }
  upcoming { Score.next(_rolls, _player) }
  aiming { _state >= Turn.position && _state <= Turn.spin }
  step { _state - Turn.position }
  current { Bars.value(step, _t) }
  since { _state == Turn.rolling ? _ticks : _t }
  locked(step) { _values[step] }
  lat { _state == Turn.position ? current : _values[0] }
  angle { _state == Turn.angle ? current : _values[1] }

  restart() {
    for (list in _rolls) list.clear()
    _player = 0
    _values = [0, 0, Tuning.forceMin, 0]
    _standing = List.filled(10, true)
    _newRack = true
    _fresh = true
    _result = ""
    _gutter = 0
    _guttered = false
    _blank = false
    _cross = null
    _field = false
    _ticks = 0
    _slow = 0
    _quiet = 0
    _changed = _rolls.count > 1
    _skipped = false
    _fed = null
    _verdict = null
    _split = null
    _leave = null
    _streak = 0
    _partyAt = 0
    prepare_()
  }

  enter_(state) {
    _state = state
    _t = 0
    if (state == Turn.scoring || state == Turn.over) _partyAt = partyStart_()
  }

  partyStart_() { Tuning.partyDelay }

  prepare_() {
    enter_(Turn.prepare)
    if (_newRack) {
      _standing = List.filled(10, true)
      _table.rack()
      _split = null
    } else {
      _table.keep(_standing)
    }
    _fresh = _newRack
    _leave = _newRack ? null : Leave.name(_standing, _rolls.reduce(0) {|sum, list| sum + list.count })
    _values = [0, 0, Tuning.forceMin, 0]
    _result = ""
    _guttered = !_newRack && _gutter != 0
    _blank = !_newRack && !_standing.contains(false)
    _cross = null
    _field = false
    _gutter = 0
    _table.hold(0)
  }

  update(accept, back, dt) {
    var events = []
    if (_state == Turn.prepare) {
      _t = _t + 1
      if (_t >= (_changed ? Tuning.turnTicks : Tuning.prepareTicks)) enter_(Turn.position)
    } else if (aiming) {
      aim_(accept, back, events)
    } else if (_state == Turn.rolling) {
      roll_(dt, events)
    } else if (_state == Turn.settling) {
      settle_(events)
    } else if (_state == Turn.scoring) {
      _t = _t + 1
      if (accept && ready) {
        events.add("confirm")
        advance_(events)
      }
    } else if (_state == Turn.over) {
      if (accept && partyTick >= Tuning.skipTicks) _skipped = true
      _t = (_t + 1).min(_partyAt + Tuning.ceremonyTicks)
    }
    return events
  }

  aim_(accept, back, events) {
    _t = _t + 1
    if (back && _state > Turn.position) {
      enter_(_state - 1)
      events.add("cancel")
    } else if (accept) {
      _values[step] = _fed == null ? Bars.lock(step, _t) : _fed
      _fed = null
      events.add("confirm")
      if (_state < Turn.spin) {
        enter_(_state + 1)
      } else {
        _ticks = 0
        _slow = 0
        _table.launch(_values[0], _values[1], _values[2])
        enter_(Turn.rolling)
        events.add("launch")
        return
      }
    }
    _table.hold(lat)
  }

  roll_(dt, events) {
    _ticks = _ticks + 1
    var ball = _table.ball
    var p = ball.position
    if (_gutter != 0) {
      _table.rideGutter(_gutter)
    } else if (p.x.abs > Dimensions.laneHalf && p.z < Dimensions.laneEnd) {
      _gutter = p.x < 0 ? -1 : 1
      _table.dropIntoGutter(_gutter)
      events.add("gutter")
    } else {
      _table.curve(_values[3], dt)
    }
    _table.curtain()
    if (!_fresh && _split != null && _cross == null && p.z >= deepest_) _cross = p.x
    _slow = ball.velocity.length < Tuning.slowSpeed ? _slow + 1 : 0
    if (p.y < Tuning.pitHidden || _slow >= Tuning.slowTicks || _ticks >= Tuning.throwTicks) {
      _table.park()
      _quiet = 0
      enter_(Turn.settling)
    }
  }

  settle_(events) {
    _t = _t + 1
    _quiet = _table.quiet(_standing) ? _quiet + 1 : 0
    if (_quiet < Tuning.quietTicks && _t < Tuning.settleTicks) return
    if (_remote == true && _verdict == null) return
    var before = 0
    var down = 0
    for (i in 0...10) {
      if (!_standing[i]) continue
      before = before + 1
      if (_verdict == null ? _table.fallen(i) : _verdict[0] & (1 << i) == 0) {
        _standing[i] = false
        down = down + 1
      }
    }
    _rolls[_player].add(down)
    _streak = Score.streak(_rolls[_player])
    if (down == before) {
      _result = _fresh ? "strike" : "spare"
    } else {
      _result = down == 0 ? "miss" : "%(down)"
    }
    if (_verdict != null) _gutter = _verdict[1]
    _field = down == 0 && !_fresh && _split != null && _gutter == 0 && _cross != null && between_(_cross)
    if (_verdict != null) _field = _verdict[2] == 1
    _verdict = null
    _newRack = down == before
    if (_fresh) _split = Split.name(_standing)
    events.add(_result)
    enter_(Turn.scoring)
  }

  deepest_ {
    var z = 0
    for (i in 0...10) {
      if (_standing[i]) z = z.max(Dimensions.pinSpots[i].z)
    }
    return z
  }

  between_(x) {
    var left = false
    var right = false
    for (i in 0...10) {
      if (!_standing[i]) continue
      if (Dimensions.pinSpots[i].x < x) left = true
      if (Dimensions.pinSpots[i].x > x) right = true
    }
    return left && right
  }

  advance_(events) {
    var list = Score.frames(_rolls[_player])
    var last = list.count - 1
    var before = _player
    if (Score.closed(list[last], last)) {
      _newRack = true
      var next = upcoming
      if (next == null) {
        enter_(Turn.over)
        events.add("over")
        return
      }
      _player = next
    }
    _changed = before != _player
    prepare_()
    events.add("rack")
  }

  save() {
    return [_state, _t, _ticks, _slow, _quiet, _player, _rolls, _values, _standing, _newRack, _fresh, _result, _gutter, _teams, _changed, _skipped, _split, _partyAt, _leave, _streak, _guttered, _blank, _cross, _field]
  }

  load(s) {
    _state = s[0]
    _t = s[1]
    _ticks = s[2]
    _slow = s[3]
    _quiet = s[4]
    _player = s[5]
    _rolls = s[6]
    _values = s[7]
    _standing = s[8]
    _newRack = s[9]
    _fresh = s[10]
    _result = s[11]
    _gutter = s[12]
    _teams = s[13]
    _changed = s[14]
    _skipped = s[15]
    _split = s[16]
    _partyAt = s[17]
    _leave = s[18]
    _streak = s[19]
    _guttered = s[20]
    _blank = s[21]
    _cross = s[22]
    _field = s[23]
  }
}
