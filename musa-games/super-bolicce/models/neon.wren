import "models/shape" for Shape

class Neon {
  static begin(high) {
    __solid = Shape.new()
    __trim = Shape.new()
    __spill = high ? Shape.new() : null
  }

  static solid { __solid }
  static trim { __trim }
  static spill { __spill }

  static models() { [model_(__solid), model_(__spill), model_(__trim)] }

  static model_(shape) { shape == null || shape.count == 0 ? null : shape.model() }
}
