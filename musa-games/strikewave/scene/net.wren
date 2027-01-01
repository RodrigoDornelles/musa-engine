import "logic/room" for Room

class Net {
  static match { __match == null ? 0 : __match }
  static match=(value) { __match = value }
  static local {
    if (__local == null) __local = Room.new()
    return __local
  }

  static room { __room == null ? (__room = Room.new()) : __room }

  static reset() {
    __room = null
    __head = null
  }

  static clients {
    var out = [0]
    out.addAll(Multiplayer.peers)
    return out
  }

  static peek() {
    if (__head == null) {
      var message = Multiplayer.receive()
      if (message != null) {
        var parts = message[1].split(" ")
        if (parts[0] == "g" && Multiplayer.isHost && message[0] != 0) Multiplayer.send(message[1])
        __head = [message[0], parts]
      }
    }
    return __head
  }

  static drop() { __head = null }

  static game(text) { Multiplayer.send("g %(match) %(Multiplayer.playerId) %(text)") }
}
