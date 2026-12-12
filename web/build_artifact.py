#!/usr/bin/env python3
"""Bundle the studio, the manual and the cheat sheet each into one self-contained page (build/6snowflake7-*.html).
Links between them point at the published site. Bundle the studio into one self-contained page (build/6snowflake7-studio.html): CSS, JS, the WebAssembly firmware and
the icons inline, the cheat sheet folded in, no service worker and no downloads. For hosts that serve one file."""
import base64
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
WEB = ROOT / "web"
sys.path.insert(0, str(WEB))
from build_site import md_to_html, page_shell  # noqa: E402

SITE_URL = "https://sfrey.github.io/6snowflake7/"
REL = "https://github.com/sfrey/6snowflake7/releases/latest"


def absolute(h: str) -> str:
    for f in ("index.html", "manual.html", "cheatsheet.html", "download.html"):
        h = h.replace(f'href="{f}', f'href="{SITE_URL}{f}')
    return h


def data_uri(path: Path, mime: str) -> str:
    return f"data:{mime};base64," + base64.b64encode(path.read_bytes()).decode("ascii")


def main():
    h = (WEB / "index.html").read_text(encoding="utf-8")
    css = (WEB / "style.css").read_text(encoding="utf-8")
    js = (WEB / "app.js").read_text(encoding="utf-8")
    wasm = base64.b64encode((WEB / "6snowflake7.wasm").read_bytes()).decode("ascii")
    icon = data_uri(WEB / "icons" / "icon-192.png", "image/png")
    cheat = md_to_html((ROOT / "docs" / "CHEATSHEET.md").read_text(encoding="utf-8"))

    h = absolute(h)
    h = h.replace("<title>6❄7 — snow-crystal music for the M-VAVE FM-1</title>",
                  "<title>6❄7 studio</title>\n<meta name=\"claude:search\" content=\"A music toy that grows a snow "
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
    lame = (WEB / "vendor" / "lame.min.js").read_text(encoding="utf-8")
    h = h.replace('<script src="vendor/lame.min.js"></script>', f"<script>\n{lame}\n</script>")
    h = h.replace('<script src="app.js"></script>',
                  f"<script>window.SNOW67_ARTIFACT=1;window.SNOW67_WASM_B64=\"{wasm}\";</script>\n<script>\n{js}\n</script>")
    h = h.replace("'icons/icon.svg'", f"'{icon}'")
    out = ROOT / "build" / "6snowflake7-studio.html"
    out.parent.mkdir(exist_ok=True)
    out.write_text(h, encoding="utf-8")
    print(f"{out}: {out.stat().st_size:,} bytes")
    docs = {"manual": ("Manual", "MANUAL.md", "The user manual for 6 Snowflake 7, beta firmware for the M-VAVE FM-1 that grows a snow crystal and plays it as a song: installing, controls, pages, moves, voices, kits, flake codes, MIDI and the browser studio. A dark winter page of headings and tables."),
            "cheatsheet": ("Cheat sheet", "CHEATSHEET.md", "A one-page cheat sheet for 6 Snowflake 7 on the M-VAVE FM-1: buttons, the knobs of every page, the performance moves held with SEL, and MIDI controllers, as tables. Printable quick reference.")}
    for name, (title, md, search) in docs.items():
        page = page_shell(title, name, md_to_html((ROOT / "docs" / md).read_text(encoding="utf-8")))
        page = page.replace(f"<title>{title} — 6❄7</title>", f"<title>6❄7 {title.lower()}</title>\n<meta name=\"claude:search\" content=\"{search}\">")
        page = page.replace('<link rel="icon" href="icons/icon.svg" type="image/svg+xml">', f'<link rel="icon" href="{icon}">')
        page = page.replace('href="download.html"', f'href="{REL}"')
        page = absolute(page)
        o = ROOT / "build" / f"6snowflake7-{name}.html"
        o.write_text(page, encoding="utf-8")
        print(f"{o}: {o.stat().st_size:,} bytes")


if __name__ == "__main__":
    main()
