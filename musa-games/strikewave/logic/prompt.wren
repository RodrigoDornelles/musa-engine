class Prompt {
  static go { 0 }
  static menu { 1 }
  static stay { 2 }
  static quit { 3 }

  static asking(choice) { choice >= stay }

  static step(choice, left, right, accept, back) {
    var next = choice
    if (left) next = asking(choice) ? quit : menu
    if (right) next = asking(choice) ? stay : go
    if (back && asking(choice)) return [menu, "cancel"]
    if (!accept) return [next, null]
    if (next == go) return [go, "advance"]
    if (next == menu) return [stay, "ask"]
    if (next == stay) return [go, "cancel"]
    return [go, "leave"]
  }
}
