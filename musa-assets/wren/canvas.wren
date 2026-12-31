class Canvas {
  construct new_(id, width, height) {
    _id = id
    _width = width
    _height = height
    _texture = Texture.new_(id)
  }
  foreign static create_(width, height)
  foreign static clear_(id, color)
  foreign static rect_(id, x, y, width, height, color)
  foreign static text_(id, font, text, x, y, color)
  static new(width, height) { Canvas.new_(create_(width, height), width, height) }
  width { _width }
  height { _height }
  texture { _texture }
  clear(color) { Canvas.clear_(_id, color) }
  rect(x, y, width, height, color) { Canvas.rect_(_id, x, y, width, height, color) }
  text(font, text, x, y, color) { Canvas.text_(_id, font.id, text.toString, x, y, color) }
}
