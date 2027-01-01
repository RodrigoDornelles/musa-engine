import "logic/room" for Room
import "config/palette" for Palette
import "logic/score" for Score
import "logic/bars" for Bars
import "logic/aim" for Aim
import "logic/teams" for Teams
import "logic/stakes" for Stakes
import "logic/split" for Split
import "logic/leave" for Leave
import "logic/prompt" for Prompt
import "logic/match" for Match, Turn
import "config/tuning" for Tuning
import "logic/table" for Table

class ScoreTests {
  static repeat_(pattern, times) {
    var out = []
    for (i in 0...times) out.addAll(pattern)
    return out
  }

  static join_(a, b) {
    var out = []
    out.addAll(a)
    out.addAll(b)
    return out
  }

  static cases_ {
    var zeros = repeat_([0], 18)
    return [
      ["20x0", repeat_([0], 20), 0, true],
      ["20x1", repeat_([1], 20), 20, true],
      ["10x(9,0)", repeat_([9, 0], 10), 90, true],
      ["21x5", repeat_([5], 21), 150, true],
      ["12x10", repeat_([10], 12), 300, true],
      ["spare then 3", join_([5, 5, 3], repeat_([0], 17)), 16, true],
      ["strike then 3,4", join_([10, 3, 4], repeat_([0], 16)), 24, true],
      ["(10,7,3)x5+10", join_(repeat_([10, 7, 3], 5), [10]), 200, true],
      ["mixed", [1, 4, 4, 5, 6, 4, 5, 5, 10, 0, 1, 7, 3, 6, 4, 10, 2, 8, 6], 133, true],
      ["10th XXX", join_(zeros, [10, 10, 10]), 30, true],
      ["10th 7/X", join_(zeros, [7, 3, 10]), 20, true],
      ["10th X7/", join_(zeros, [10, 7, 3]), 20, true],
      ["10th 0/5", join_(zeros, [0, 10, 5]), 15, true],
      ["10th open", join_(zeros, [3, 4]), 7, true],
      ["partial strike", [10], 0, false],
      ["partial spare", [5, 5], 0, false]
    ]
  }

  static run() {
    __checks = 0
    var failures = []
    for (test in cases_) {
      var total = Score.total(test[1])
      if (total != test[2]) failures.add("%(test[0]): total %(total), expected %(test[2])")
      if (Score.done(test[1]) != test[3]) failures.add("%(test[0]): done %(Score.done(test[1])), expected %(test[3])")
    }
    check_(failures, "mixed cumulative", Score.cumulative(cases_[8][1]), [5, 14, 29, 49, 60, 61, 77, 97, 117, 133])
    check_(failures, "partial strike frame", Score.cumulative([10])[0], null)
    check_(failures, "partial spare frame", Score.cumulative([5, 5])[0], null)
    check_(failures, "marks 10th 0/5", Score.marks(join_(zeros_, [0, 10, 5]))[9], ["-", "/", "5"])
    check_(failures, "marks 10th X7/", Score.marks(join_(zeros_, [10, 7, 3]))[9], ["X", "7", "/"])
    check_(failures, "marks 10th XXX", Score.marks(join_(zeros_, [10, 10, 10]))[9], ["X", "X", "X"])
    check_(failures, "marks spare and strike", Score.marks([5, 5, 10]), [["5", "/"], ["X"]])
    var six = [[10, 3, 4], [1, 1], [9, 0], [2, 2], [5, 4], [3, 3]]
    check_(failures, "teams order 2", Teams.order(6, 2), [0, 2, 4, 1, 3, 5])
    check_(failures, "teams order 3", Teams.order(6, 3), [0, 3, 1, 4, 2, 5])
    check_(failures, "team A of 2", Teams.total(six, 2, 0), 42)
    check_(failures, "team B of 2", Teams.total(six, 2, 1), 12)
    check_(failures, "team C of 3", Teams.total(six, 3, 2), 15)
    check_(failures, "winner 2 teams", Teams.winners(six, 2), [0])
    check_(failures, "winner individual", Teams.winners(six, 0), [0])
    check_(failures, "tie", Teams.winners([[1, 1], [2, 0]], 0), [0, 1])
    check_(failures, "allowed 3 teams", Teams.fit(3, 1), 6)
    check_(failures, "fit 2 teams", [Teams.fit(2, 1), Teams.fit(2, 3), Teams.fit(2, 5)], [2, 4, 6])
    check_(failures, "step wraps", [Teams.step(2, 6, 1), Teams.step(0, 1, -1)], [2, 6])
    check_(failures, "again after strike", Score.again([10]), true)
    check_(failures, "no again open", Score.again([3, 4]), false)
    check_(failures, "no again partial", Score.again([10, 3]), false)
    check_(failures, "no again spare 0-10", Score.again([0, 10]), false)
    check_(failures, "again 9th", Score.again(List.filled(9, 10)), true)
    check_(failures, "no again 10th", Score.again(List.filled(10, 10)), false)
    check_(failures, "streak none", [Score.streak([]), Score.streak([10, 3]), Score.streak([0, 10])], [0, 0, 0])
    check_(failures, "streak 3", Score.streak([4, 5, 10, 10, 10]), 3)
    check_(failures, "streak 10th", Score.streak(List.filled(12, 10)), 12)
    check_(failures, "shown frame after spare", Score.shownFrame([5, 5], true), 1)
    check_(failures, "shown frame after open", Score.shownFrame([3, 4], true), 1)
    check_(failures, "shown frame aiming", Score.shownFrame([3, 4], false), 2)
    check_(failures, "signature follows content", Score.signature([[1, 2]]) == Score.signature([[2, 1]]), false)
    check_(failures, "signature follows owner", Score.signature([[1], []]) == Score.signature([[], [1]]), false)
    check_(failures, "next keeps open frame", Score.next([[3], []], 0), 0)
    check_(failures, "next passes turn", Score.next([[3, 4], []], 0), 1)
    check_(failures, "next repeats after strike", Score.next([[10], []], 0), 0)
    check_(failures, "next skips finished", Score.next([repeat_([0], 20), repeat_([0], 18), repeat_([0], 20)], 2), 1)
    check_(failures, "next ends the game", Score.next([repeat_([0], 20), repeat_([0], 20)], 1), null)
    check_(failures, "ranking individual", Teams.ranking(six, 0), [0, 2, 4, 5, 3, 1])
    check_(failures, "ranking teams", Teams.ranking(six, 2), [0, 2, 4, 5, 3, 1])
    check_(failures, "pending total", [Score.pending([]), Score.pending([10]), Score.pending([3, 4])], [false, true, false])
    check_(failures, "perfect", Score.total(List.filled(12, 10)), 300)
    for (step in 0...4) {
      check_(failures, "bar %(step) start point", (Bars.unit(step, Bars.value(step, 0)) * 1000).round, step == 2 ? 250 : 500)
      check_(failures, "bar %(step) starts rising", Bars.value(step, 1) > Bars.value(step, 0), true)
    }
    check_(failures, "aim straight", (Aim.x(0.1, 0, 6, 0, 18) * 1000).round, 100)
    check_(failures, "aim no curve before 12m", Aim.x(0, 1, 6, 1, 12), Aim.x(0, 1, 6, 0, 12))
    check_(failures, "aim curves after 12m", Aim.x(0, 0, 6, 1, 18) > 0, true)
    check_(failures, "aim curves to the other side", Aim.x(0, 0, 6, -1, 18) < 0, true)
    table_(failures)
    stakes_(failures)
    splits_(failures)
    leaves_(failures)
    prompt_(failures)
    party_(failures)
    room_(failures)
    return failures
  }

  static table_(failures) {
    var table = Table.new()
    var only = List.filled(10, false)
    only[0] = true
    var pin = table.pins[0]
    pin.setPosition([0, 0.07, 18.5])
    pin.setRotation([0, 0, Num.pi / 2])
    pin.setAngularVelocity([0, 0, 2])
    check_(failures, "fallen pin rolling is quiet", table.quiet(only), true)
    only[1] = true
    table.pins[1].setVelocity([1, 0, 0])
    check_(failures, "standing pin moving waits", table.quiet(only), false)
    check_(failures, "wobbling pin blinks", table.moving(1), true)
    check_(failures, "resting pin does not blink", table.moving(3), false)
    table.world.destroy()
  }

  static rack_(pins) { (1..10).map {|n| pins.contains(n) }.toList }

  static press_(choice, keys) {
    return Prompt.step(choice, keys.contains("left"), keys.contains("right"), keys.contains("a"), keys.contains("b"))
  }

  static prompt_(failures) {
    check_(failures, "A continues by default", press_(Prompt.go, ["a"]), [Prompt.go, "advance"])
    check_(failures, "left picks menu", press_(Prompt.go, ["left"]), [Prompt.menu, null])
    check_(failures, "left twice stays on menu", press_(Prompt.menu, ["left"]), [Prompt.menu, null])
    check_(failures, "menu asks with no selected", press_(Prompt.menu, ["a"]), [Prompt.stay, "ask"])
    check_(failures, "A on the question keeps playing", press_(Prompt.stay, ["a"]), [Prompt.go, "cancel"])
    check_(failures, "B closes the question", press_(Prompt.quit, ["b"]), [Prompt.menu, "cancel"])
    check_(failures, "yes needs a direction", press_(Prompt.stay, ["left"]), [Prompt.quit, null])
    check_(failures, "yes leaves", press_(Prompt.quit, ["a"]), [Prompt.go, "leave"])
    var choice = Prompt.go
    var seen = []
    for (i in 0...6) {
      var step = press_(choice, ["a"])
      choice = step[0]
      seen.add(step[1])
    }
    check_(failures, "mashing A never leaves", seen.contains("leave") || seen.contains("ask"), false)
  }

  static scoring_(match, table, result, rolls, split) {
    var state = match.save()
    state[0] = Turn.scoring
    state[1] = 0
    state[6] = [rolls]
    state[11] = result
    state[16] = split
    state[19] = Score.streak(rolls)
    match.load(state)
  }

  static wait_(match, ticks) {
    for (i in 0...ticks) match.update(false, false, 1 / 60)
  }

  static party_(failures) {
    var table = Table.new()
    var match = Match.new(table, 1, 0)
    for (case in [["strike", [10], null, Tuning.strikeLock, Tuning.strikeParty], ["strike", [10, 10, 10], null, Tuning.strikeLock, Tuning.turkeyParty],
        ["spare", [5, 5], null, Tuning.spareLock, Tuning.spareParty], ["spare", [8, 2], "7-10", Tuning.strikeLock, Tuning.strikeParty],
        ["3", [3], null, Tuning.okTicks, Tuning.plainParty]]) {
      scoring_(match, table, case[0], case[1], case[2])
      wait_(match, case[3] - 1)
      check_(failures, "%(case[0]) locked", match.ready, false)
      match.update(true, false, 1 / 60)
      check_(failures, "%(case[0]) advances at the lock", match.state != Turn.scoring, true)
      scoring_(match, table, case[0], case[1], case[2])
      wait_(match, case[4] - 1)
      check_(failures, "%(case[0]) buttons wait for the party", match.prompting, false)
      wait_(match, 1)
      check_(failures, "%(case[0]) buttons after the party", match.prompting, true)
    }
    table.world.destroy()
  }

  static leaves_(failures) {
    check_(failures, "big four", Leave.name(rack_([4, 6, 7, 10])), "BIG FOUR")
    check_(failures, "bedposts", Leave.name(rack_([7, 10])), "BEDPOSTS")
    check_(failures, "greek church", Leave.name(rack_([4, 6, 7, 9, 10])), "GREEK CHURCH")
    check_(failures, "sleeper", Leave.name(rack_([2, 8])), "SLEEPER")
    check_(failures, "unnamed leave", Leave.name(rack_([4, 6, 7])), null)
    check_(failures, "single pin is a tap", Leave.name(rack_([10])), "TAP")
    var table = Table.new()
    var match = Match.new(table, 1, 0)
    var state = match.save()
    state[0] = Turn.scoring
    state[6] = [[6]]
    state[8] = rack_([4, 6, 7, 10])
    state[9] = false
    state[10] = true
    state[11] = "6"
    match.load(state)
    wait_(match, Tuning.okTicks)
    match.update(true, false, 1 / 60)
    check_(failures, "leave named before the spare ball", match.leave, "GOLDEN GATE")
    state = match.save()
    state[0] = Turn.scoring
    state[1] = 0
    state[6] = [[0]]
    state[8] = rack_(1..10)
    state[9] = false
    state[10] = false
    state[11] = "miss"
    state[12] = 1
    match.load(state)
    wait_(match, Tuning.okTicks)
    match.update(true, false, 1 / 60)
    state = match.save()
    state[11] = "spare"
    match.load(state)
    check_(failures, "spare after a gutter ball is a wombat", match.opening, "WOMBAT")
    check_(failures, "bedposts alternate", Leave.name(rack_([7, 10]), 1), "GOAL POSTS")
    table.world.destroy()
  }

  static splits_(failures) {
    check_(failures, "diagram mask", Split.mask("7-10"), (1 << 6) | (1 << 9))
    check_(failures, "diagram count", Split.count(Split.mask("4-6-7-10")), 4)
    for (pins in [[7, 10], [4, 6], [2, 7], [3, 10], [4, 5], [5, 7], [5, 6], [4, 6, 7, 10], [8, 10], [2, 3], [9, 10]]) {
      check_(failures, "split %(pins)", Split.name(rack_(pins)), pins.join("-"))
    }
    for (pins in [[1, 3], [1, 10], [2, 4], [4, 7], [3, 6, 10], [2, 4, 5, 8], [7], [3, 5, 6]]) {
      check_(failures, "not a split %(pins)", Split.name(rack_(pins)), null)
    }
  }

  static says_(failures, name, rolls, teams, player, options) {
    __checks = __checks + 1
    var parts = Stakes.lines(rolls, teams, player)
    if (!options.any {|text| parts.contains(text) }) failures.add("%(name): %(parts), expected one of %(options)")
  }

  static mute_(failures, name, rolls, teams, player, word) {
    __checks = __checks + 1
    var line = Stakes.line(rolls, teams, player)
    if (line.contains(word)) failures.add("%(name): %(line) should not say %(word)")
  }

  static stakes_(failures) {
    check_(failures, "twelve strikes are a perfect game", Stakes.run(12), "PERFECT GAME")
    var strike = ["STRIKE VIRA O JOGO", "SÓ O STRIKE VIRA", "STRIKE PASSA NA FRENTE"]
    var spare = ["SPARE TE COLOCA NA FRENTE", "O SPARE VIRA O JOGO", "FECHA O SPARE E PASSA"]
    var one = ["1 PINO VIRA O JOGO", "UM PINO E VOCÊ PASSA", "SÓ 1 PINO PRA VIRAR"]
    var missing = ["FALTA 1 PINO PRO SPARE", "UM PINO PRO SPARE", "SPARE A 1 PINO"]
    says_(failures, "only the strike passes", [[0, 0], [9, 0]], 0, 0, strike)
    says_(failures, "pins on a full rack", [[3, 4], [9, 0]], 0, 0, ["3 PINOS VIRAM O JOGO", "3 PINOS PRA VIRAR", "DERRUBE 3 E PASSE"])
    says_(failures, "one pin left passes", [[10, 9], [9, 0, 9, 0, 9, 0, 2, 0]], 0, 0, one)
    says_(failures, "one pin left to spare", [[9], [9, 0]], 0, 0, missing)
    says_(failures, "part of the pins left passes", [[3], [8, 0]], 0, 0, ["6 PINOS VIRAM O JOGO", "6 PINOS PRA VIRAR", "DERRUBE 6 E PASSE"])
    says_(failures, "only the spare passes", [[3], [9, 0]], 0, 0, spare)
    mute_(failures, "spare too short", [[3], [10, 9, 0]], 0, 0, "VIRA")
    mute_(failures, "rival pending strike counts", [[3, 4], [10]], 0, 0, "3 PINOS")
    mute_(failures, "own pending bonus already leads", [[10, 10], [9, 0, 9, 0]], 0, 0, "VIRA")
    says_(failures, "own pending bonus leads", [[10, 10], [9, 0, 9, 0]], 0, 0, ["J2 NA COLA  +12", "J2 NA SUA COLA  +12"])
    says_(failures, "double on the line", [[10], [9, 0]], 0, 0, ["VALE O DOUBLE", "OUTRO E É DOUBLE"])
    says_(failures, "tied", [[9, 0], [9, 0]], 0, 0, ["EMPATADO COM J2", "TUDO IGUAL COM J2"])
    says_(failures, "tie broken by a pin", [[9, 0], [9, 0]], 0, 0, ["1 PINO DESEMPATA", "UM PINO DECIDE"])
    says_(failures, "team flip", [[3, 4], [9, 0], [2, 2], [1, 2]], 2, 0, ["2 PINOS VIRAM O JOGO", "2 PINOS PRA VIRAR", "DERRUBE 2 E PASSE"])
    says_(failures, "team lead", [[9, 0, 9, 0, 9, 0], [], [9, 0], []], 2, 0, ["TIME B NA FRENTE POR 36", "TIME A LIDERA POR 36", "TIME A SOBRANDO  +36"])
    says_(failures, "cannot lose", [repeat_([10], 9), repeat_([0], 18)], 0, 0, ["JÁ ESTÁ GANHO", "PODE COMEMORAR"])
    says_(failures, "cannot win", [repeat_([0], 18), repeat_([10], 9)], 0, 0, ["AGORA É PELA HONRA", "SÓ PELA DIVERSÃO"])
    says_(failures, "blank balls", [[0, 0]], 0, 0, ["2 BOLAS EM BRANCO", "OS PINOS AGRADECEM", "HORA DE ACORDAR"])
    check_(failures, "solo quiet", Stakes.line([[3, 4]], 0, 0), "")
    check_(failures, "nobody is close before scoring", Stakes.line([[3, 4], []], 0, 0), "")
    check_(failures, "same words never twice in a row", Stakes.lines([[9], [9, 0]], 0, 0)[0] != Stakes.lines([[9], [9, 0, 0]], 0, 0)[0], true)
    check_(failures, "ceiling of a fresh game", Stakes.ceiling([]), 300)
    check_(failures, "ceiling after an open ball", Stakes.ceiling([7]), 290)
    check_(failures, "floor keeps the pending strike", Stakes.floor([10, 10]), 30)
    check_(failures, "sequence names", [1, 2, 3, 4].map {|n| Stakes.title(n) }.toList, ["STRIKE!", "DOUBLE!", "TURKEY!", "4 SEGUIDOS!"])
    check_(failures, "sequence broken", Stakes.broken([10, 10, 4]), true)
    check_(failures, "single strike is not broken", Stakes.broken([10, 4]), false)
    check_(failures, "broken only once", Stakes.broken([10, 10, 4, 3]), false)
    check_(failures, "last ball", Stakes.last(join_(zeros_, [10, 10])), true)
    check_(failures, "not yet last ball", Stakes.last(join_(zeros_, [3])), false)
    check_(failures, "fresh after spare", Stakes.fresh(join_(zeros_, [7, 3])), true)
    check_(failures, "not fresh after 10th X4", Stakes.fresh(join_(zeros_, [10, 4])), false)
  }

  static room_(failures) {
    var room = Room.new()
    room.sync([0])
    room.toggle(0)
    check_(failures, "one player cannot start", room.canStart, false)
    room.sync([0, 1])
    check_(failures, "waits for everyone", room.canStart, false)
    room.toggle(1)
    check_(failures, "two ready players start", room.canStart, true)
    room.teams = 2
    check_(failures, "changing the mode clears ready", room.ready, false)
    check_(failures, "teams alternate", [room.size(0), room.size(1)], [1, 1])
    room.sync([0, 1, 2])
    room.toggle(0)
    room.toggle(1)
    room.toggle(2)
    check_(failures, "unbalanced teams cannot start", [room.balanced, room.canStart], [false, false])
    room.sync([0, 1, 2, 3])
    check_(failures, "newcomers fill the short team", [room.size(0), room.size(1)], [2, 2])
    check_(failures, "seats alternate teams", room.order.map {|m| m[1] }.toList, [0, 1, 0, 1])
    room.sync([0, 2])
    check_(failures, "leaving rebalances the teams", [room.size(0), room.size(1)], [1, 1])
    check_(failures, "modes follow the player count", [Room.modesFor(1), Room.modesFor(4), Room.modesFor(6)], [[0], [0, 2], [0, 2, 3]])
    room.sync([0, 1, 2, 3, 4, 5])
    check_(failures, "a full room is balanced", [room.size(0), room.size(1)], [3, 3])
    var copy = Room.new()
    var parts = room.encode().split(" ")
    copy.decode(parts[0], parts[1])
    check_(failures, "room survives the wire", copy.encode(), room.encode())
    room.sync([0, 1])
    check_(failures, "leavers are removed", room.count, 2)
    room.sync([0, 1, 2, 3])
    room.teams = 2
    check_(failures, "teammates do not trade", room.exchange(0, 2), false)
    room.exchange(0, 1)
    check_(failures, "trading keeps teams balanced", [room.balanced, room.find(0)[1]], [true, 1])
    check_(failures, "seats follow the swap", room.numbers(room.order), [1, 0, 2, 3])
    room.teams = 0
    room.exchange(0, 2)
    check_(failures, "players trade colours", [room.find(0)[1], room.numbers(room.order)], [2, [0, 1, 2, 3]])
    Palette.colors = room.colors(room.order)
    var seen = [0, 2, 1].map {|i| "%(Palette.glow(i))" }.toList
    var trail = [Palette.slot(0), Palette.slot(2), Palette.slot(1)]
    Palette.colors = null
    check_(failures, "traded colours reach the match", [trail, seen], [[2, 0, 1], [2, 0, 1].map {|i| "%(Palette.glow(i))" }.toList])
    Palette.colors = null
    room.sync([0, 1, 2])
    check_(failures, "colours close the gap", [room.find(0)[1], room.find(1)[1], room.find(2)[1]], [2, 1, 0])
  }

  static zeros_ { repeat_([0], 18) }

  static check_(failures, name, got, expected) {
    __checks = __checks + 1
    if (got.toString != expected.toString) failures.add("%(name): %(got), expected %(expected)")
  }

  static count { cases_.count + __checks }
}
