import "logic/score_tests" for ScoreTests

class TestScene is Scene {
  construct new() {
    super()
  }

  setup() {
    I18n.load("i18n")
    I18n.language = "pt-BR"
    _failures = ScoreTests.run()
    for (failure in _failures) Engine.log("score test FAIL %(failure)")
    Engine.log("score tests: %(ScoreTests.count) checks, %(_failures.count) failures")
  }

  draw() { Draw.text(Font.default(32), "score tests: %(_failures.count) failures", 40, 40, Vec4.white) }
}
