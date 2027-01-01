class Style {
  static balls { 3 }

  static pins { __pins == null ? 2 : __pins }
  static pins=(value) { __pins = (value + 4) % 4 }
  static wear { [0, 0.15, 0.35, 0.8][pins] }
  static pinName { I18n.t(["NEW PINS", "LIKE-NEW PINS", "WORN PINS", "OLD PINS"][pins]) }

  static ball { __ball == null ? 0 : __ball }
  static ball=(value) { __ball = (value + balls) % balls }
  static ballName { I18n.t(["STRIPE", "SOLID", "MARBLE"][ball]) }
}
