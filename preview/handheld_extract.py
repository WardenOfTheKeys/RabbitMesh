"""Stage production views for the native display test. All device services stay mocked."""
import re
import sys
from pathlib import Path

stage = Path(sys.argv[1])
def source(filename):
    return (Path("src") / filename).read_text(encoding="utf-8")

def span(text, start, end):
    a = text.index(start)
    return text[a:text.index(end, a + len(start))]

def view(name, text):
    return span(text, "class " + name + " : public View {", "\n};") + "\n};\n"

ui = source("ui.cpp")
methods = []
for m in ("rotate", "roll", "press", "backspace", "key", "touch"):
    match = re.search(r"^(?:bool|void) MenuView::"+m+r"\(.*?^}", ui, re.S | re.M)
    if not match:
        raise ValueError("Missing MenuView::" + m)
    methods.append(match.group(0))
(stage / "controls.inc").write_text("\n".join(methods)+"\n")

settings = source("settings_ui.cpp")
names = re.findall(r'^\s*\{"([^"]+)"', span(settings, "static const Tile TILES[]", "\n};"), re.M)
assert len(names)==18
out = ["static const DemoTile TILES[] = {"]
out += ['  {"'+n+'", '+str(i)+'},' for i,n in enumerate(names)]
out += ["};", "constexpr int TILE_N = sizeof(TILES)/sizeof(TILES[0]);"]
grid = view("SettingsGrid",settings)
# The host adapter has only the 320x240 renderer. Skip the pager-only font path.
grid = grid[:grid.index("        g.fillRoundRect(x, y, TW")] + grid[grid.index("      }\n    }\n    g.clearClipRect();"):]
out += [grid, "#if BOARD_HAS_TOUCH"]
panel = view("QuickPanel",settings)
panel = panel[:panel.index("  static void glyph(")] + panel[panel.index("  void slider("):]
out += [panel.replace("private:", "public:"), "#else"]
menu = span(settings,"static void keyQuickSettings(bool fromGrid) {","\n}")+"\n}"
menu = menu.replace("String(app::brightnessNow())","std::to_string(app::brightnessNow())")
menu = menu.replace("String(ui_settings.volume)","std::to_string(ui_settings.volume)")
out += [menu, "#endif"]

drive = source("drive.cpp")
out.append(span(drive,"static bool reviewAvailable() {","\n}")+"\n}")
for name in ("DriveView", "SummaryView"):
    body = span(view(name,drive),"  void press() override", "  bool coasts()")
    out.append("struct "+name+" : View {\n  void draw(Canvas&) override {}\n"+body+"};")
finds=view("FindsView",source("finds.cpp"))
out.append("struct ResultView : ResultFixture {")
out.append(span(finds, "  void rotate(int d)", "  bool coasts()"))
out.append(finds[finds.index("  void setList(int l)"):])
runs = source("wardrive.cpp")
out.append(span(runs,"static int8_t bestReviewValue() {","\n}")+"\n}")
out.append(view("RunReviewView",runs))
deck = source("deck.cpp")
hub = view("HubView",deck)
out += [span(deck, "enum TileId :", "class HubView"),
        "struct Tools : View { int _focus=0, launched=-1; static constexpr int N=T_COUNT;",
        "void draw(Canvas&) override {} void launch(int i){ launched=i; }",
        span(hub, "  void rotate(int d)", "\nprivate:"),"};"]
dash = source("m9/dashboard.cpp")
out += ["#if !BOARD_HAS_TOUCH",
        "struct DockItem { char key; void (*open)(); };",
        "static const DockItem DOCK[]={{'s',app::openSettings}};",
        "namespace app { void lock(){} void openQuickSettings(){keyQuickSettings(false);} }",
        "struct Dashboard : View { void draw(Canvas&) override {}",
        span(dash, "  void key(char c) override", "  bool backspace()"),"};", "#endif"]
(stage / "handheld.inc").write_text("\n".join(out)+"\n")
