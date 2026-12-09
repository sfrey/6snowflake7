#!/usr/bin/env python3
"""Bundle the studio into one self-contained page (build/sixfold-studio.html): CSS, JS, the WebAssembly firmware and
the icons inline, the cheat sheet folded in, no service worker and no downloads. For hosts that serve one file."""
import base64
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
WEB = ROOT / "web"
sys.path.insert(0, str(WEB))
from build_site import md_to_html  # noqa: E402


def data_uri(path: Path, mime: str) -> str:
    return f"data:{mime};base64," + base64.b64encode(path.read_bytes()).decode("ascii")


def main():
    h = (WEB / "index.html").read_text(encoding="utf-8")
    css = (WEB / "style.css").read_text(encoding="utf-8")
    js = (WEB / "app.js").read_text(encoding="utf-8")
    wasm = base64.b64encode((WEB / "sixfold.wasm").read_bytes()).decode("ascii")
    icon = data_uri(WEB / "icons" / "icon-192.png", "image/png")
    cheat = md_to_html((ROOT / "docs" / "CHEATSHEET.md").read_text(encoding="utf-8"))

    h = h.replace("<title>SIXFOLD — snow-crystal music for the M-VAVE FM-1</title>",
                  "<title>SIXFOLD studio</title>\n<meta name=\"claude:search\" content=\"A music toy that grows a snow "
                  "crystal from temperature and humidity and plays it as a song, one section per arm. Drag a weather "
                  "pad, pick a style, hold performance moves and play a keyboard. A dark winter-night page with a large "
                  "glowing hexagonal snowflake. Also called a generative music box or snowflake synthesizer.\">")
    h = re.sub(r'<link rel="(icon|apple-touch-icon)"[^>]*>\n', "", h)
    h = h.replace('<link rel="manifest" href="manifest.webmanifest">\n', "")
    h = h.replace('<link rel="stylesheet" href="style.css">', f"<link rel=\"icon\" href=\"{icon}\">\n<style>\n{css}\n"
                  ".cheat table{width:100%;border-collapse:collapse;font-size:14px;margin:10px 0}"
                  ".cheat th,.cheat td{border:1px solid var(--line);padding:6px 8px;text-align:left}"
                  ".cheat h1{font-size:18px}\n</style>")
    h = h.replace('src="icons/icon-192.png"', f'src="{icon}"')
    h = re.sub(r'\s*<nav aria-label="Site">.*?</nav>', "", h, flags=re.S)
    h = h.replace("</main>", f"""  <section class="panel cheat" aria-labelledby="t-cheat">
    <details>
      <summary><h2 id="t-cheat">On the FM-1 itself</h2></summary>
      {cheat}
    </details>
  </section>
</main>""")
    h = h.replace('<script src="app.js"></script>',
                  f"<script>window.SIXFOLD_ARTIFACT=1;window.SIXFOLD_WASM_B64=\"{wasm}\";</script>\n<script>\n{js}\n</script>")
    h = h.replace("'icons/icon.svg'", f"'{icon}'")
    out = ROOT / "build" / "sixfold-studio.html"
    out.parent.mkdir(exist_ok=True)
    out.write_text(h, encoding="utf-8")
    print(f"{out}: {out.stat().st_size:,} bytes")


if __name__ == "__main__":
    main()
