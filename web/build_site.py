#!/usr/bin/env python3
"""Build the static SIXFOLD site in site/: the studio (index.html, app.js, style.css, sixfold.wasm), the manual and
cheat sheet (from docs/), and a download page for the firmware (build/sixfold.fwsc, when it has been built)."""
import hashlib
import html
import re
import shutil
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
WEB = ROOT / "web"
DOCS = ROOT / "docs"
SITE = ROOT / "site"

DOC_CSS = """
:root { color-scheme: dark; }
* { box-sizing: border-box; }
body {
  margin: 0; background: radial-gradient(circle at top, #1b3157 0%, #0b1628 65%);
  color: #eaf4ff; font-family: system-ui, -apple-system, Segoe UI, Roboto, sans-serif;
  line-height: 1.6;
}
header {
  position: sticky; top: 0; z-index: 10; backdrop-filter: blur(12px);
  background: rgba(11, 22, 40, 0.9); border-bottom: 1px solid rgba(188, 214, 242, 0.2);
}
.bar {
  max-width: 960px; margin: 0 auto; padding: 12px 20px;
  display: flex; flex-wrap: wrap; align-items: center; justify-content: space-between; gap: 12px;
}
.brand { font-weight: 800; letter-spacing: 0.08em; color: #bcd6f2; text-decoration: none; }
nav { display: flex; flex-wrap: wrap; gap: 14px; font-size: 14px; }
nav a { color: #bcd6f2; text-decoration: none; padding: 4px 8px; border-radius: 6px; }
nav a:hover, nav a.active { color: #fff; background: rgba(188, 214, 242, 0.14); }
main { max-width: 960px; margin: 28px auto 64px; padding: 0 20px; }
h1 { font-size: 28px; margin: 0 0 12px; color: #fff; }
h2 { font-size: 20px; margin: 28px 0 10px; color: #cfe4fb; border-bottom: 1px solid rgba(255,255,255,0.1); padding-bottom: 6px; }
h3 { font-size: 16px; margin: 18px 0 8px; color: #ffc46b; }
p, li { color: #d6e4f3; font-size: 15px; }
ul, ol { padding-left: 22px; }
li { margin: 5px 0; }
code {
  background: rgba(255,255,255,0.08); color: #e6f1ff; padding: 1px 5px;
  border-radius: 4px; font-family: ui-monospace, SFMono-Regular, Menlo, monospace; font-size: 0.9em;
}
pre {
  background: rgba(6, 12, 23, 0.85); border: 1px solid rgba(255,255,255,0.12);
  border-radius: 10px; padding: 14px; overflow-x: auto;
}
pre code { background: none; padding: 0; }
table { width: 100%; border-collapse: collapse; margin: 14px 0 22px; font-size: 13.5px; }
th, td {
  text-align: left; padding: 8px 10px; border: 1px solid rgba(255,255,255,0.12);
  vertical-align: top;
}
th { background: rgba(188, 214, 242, 0.12); color: #e6f1ff; font-weight: 700; }
tr:nth-child(even) td { background: rgba(255,255,255,0.02); }
.card {
  background: rgba(19, 36, 63, 0.95); border: 1px solid rgba(188, 214, 242, 0.25);
  border-radius: 14px; padding: 24px; max-width: 600px;
}
.dl-btn {
  display: inline-block; margin-top: 14px; padding: 12px 22px; border-radius: 10px;
  background: #ffc46b; color: #1a1205;
  font-weight: 700; text-decoration: none;
}
.meta {
  display: grid; grid-template-columns: auto 1fr; gap: 6px 14px; margin: 14px 0;
  font-family: ui-monospace, SFMono-Regular, Menlo, monospace; font-size: 13px;
}
.meta .k { color: #8aa3c2; }
@media print {
  body { background: #fff; color: #111; }
  header { display: none; }
  h1, h2, h3, p, li, th, td, code { color: #111 !important; border-color: #bbb !important; background: transparent !important; }
  th { background: #eee !important; }
}
"""

def md_inline(text: str) -> str:
    s = html.escape(text)
    s = re.sub(r"`([^`]+)`", r"<code>\1</code>", s)
    s = re.sub(r"\*\*([^*]+)\*\*", r"<strong>\1</strong>", s)
    s = re.sub(r"\*([^*]+)\*", r"<em>\1</em>", s)
    s = re.sub(r"\[([^\]]+)\]\(([^)]+)\)", r'<a href="\2" style="color:#bcd6f2;">\1</a>', s)
    return s

def md_to_html(md: str) -> str:
    lines = md.splitlines()
    out = []
    i = 0
    in_ul = False
    in_ol = False
    in_code = False
    def close_lists():
        nonlocal in_ul, in_ol
        if in_ul: out.append("</ul>"); in_ul = False
        if in_ol: out.append("</ol>"); in_ol = False
    while i < len(lines):
        line = lines[i]
        if line.startswith("```"):
            close_lists()
            if not in_code:
                out.append("<pre><code>")
                in_code = True
            else:
                out.append("</code></pre>")
                in_code = False
            i += 1
            continue
        if in_code:
            out.append(html.escape(line))
            i += 1
            continue
        st = line.strip()
        if not st or st == "---":
            close_lists()
            if st == "---":
                out.append('<hr style="border:0;border-top:1px solid rgba(255,255,255,0.1);margin:24px 0;" />')
            i += 1
            continue
        # Table
        if st.startswith("|") and i + 1 < len(lines) and re.match(r"^\|[\s\-:|]+\|$", lines[i + 1].strip()):
            close_lists()
            headers = [c.strip() for c in st.strip("|").split("|")]
            out.append("<table><thead><tr>" + "".join(f"<th>{md_inline(h)}</th>" for h in headers) + "</tr></thead><tbody>")
            i += 2
            while i < len(lines) and lines[i].strip().startswith("|"):
                cols = [c.strip() for c in lines[i].strip().strip("|").split("|")]
                out.append("<tr>" + "".join(f"<td>{md_inline(c)}</td>" for c in cols) + "</tr>")
                i += 1
            out.append("</tbody></table>")
            continue
        if st.startswith("### "):
            close_lists(); out.append(f"<h3>{md_inline(st[4:])}</h3>"); i += 1; continue
        if st.startswith("## "):
            close_lists(); out.append(f"<h2>{md_inline(st[3:])}</h2>"); i += 1; continue
        if st.startswith("# "):
            close_lists(); out.append(f"<h1>{md_inline(st[2:])}</h1>"); i += 1; continue
        if st.startswith("- "):
            if in_ol: out.append("</ol>"); in_ol = False
            if not in_ul: out.append("<ul>"); in_ul = True
            out.append(f"<li>{md_inline(st[2:])}</li>"); i += 1; continue
        m_ol = re.match(r"^\d+\.\s+(.*)$", st)
        if m_ol:
            if in_ul: out.append("</ul>"); in_ul = False
            if not in_ol: out.append("<ol>"); in_ol = True
            out.append(f"<li>{md_inline(m_ol.group(1))}</li>"); i += 1; continue
        close_lists()
        out.append(f"<p>{md_inline(st)}</p>")
        i += 1
    close_lists()
    return "\n".join(out)

def page_shell(title: str, active: str, body: str) -> str:
    def cur(name: str) -> str:
        return ' aria-current="page"' if active == name else ""
    return f"""<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8" />
<meta name="viewport" content="width=device-width,initial-scale=1" />
<title>{html.escape(title)} — SIXFOLD</title>
<link rel="icon" href="icons/icon.svg" type="image/svg+xml">
<style>{DOC_CSS}</style>
</head>
<body>
<header><div class="bar">
  <a class="brand" href="index.html">SIXFOLD</a>
  <nav aria-label="Site">
    <a href="index.html"{cur("home")}>Studio</a>
    <a href="manual.html"{cur("manual")}>Manual</a>
    <a href="cheatsheet.html"{cur("cheatsheet")}>Cheat sheet</a>
    <a href="download.html"{cur("download")}>Download</a>
  </nav>
</div></header>
<main>{body}</main>
</body>
</html>
"""


def main():
    if SITE.exists():
        shutil.rmtree(SITE)
    SITE.mkdir(parents=True)
    for fn in ("index.html", "style.css", "app.js", "sixfold.wasm", "manifest.webmanifest", "sw.js"):
        shutil.copy2(WEB / fn, SITE / fn)
    shutil.copytree(WEB / "icons", SITE / "icons")
    if (WEB / "words").is_dir():
        shutil.copytree(WEB / "words", SITE / "words")

    manual_md = (DOCS / "MANUAL.md").read_text(encoding="utf-8")
    cheat_md = (DOCS / "CHEATSHEET.md").read_text(encoding="utf-8")
    (SITE / "manual.html").write_text(page_shell("Manual", "manual", md_to_html(manual_md)), encoding="utf-8")
    (SITE / "cheatsheet.html").write_text(page_shell("Cheat sheet", "cheatsheet", md_to_html(cheat_md)), encoding="utf-8")

    fw = ROOT / "build" / "sixfold.fwsc"
    if fw.exists():
        data = fw.read_bytes()
        shutil.copy2(fw, SITE / "sixfold.fwsc")
        card = f"""<p>The firmware package for the M-VAVE FM-1 (identity <code>FM-1_94N</code>).</p>
      <div class="meta">
        <span class="k">File</span><span>sixfold.fwsc</span>
        <span class="k">Size</span><span>{len(data):,} bytes</span>
        <span class="k">SHA-256</span><span style="word-break:break-all;">{hashlib.sha256(data).hexdigest()}</span>
      </div>
      <a class="dl-btn" href="sixfold.fwsc" download>Download sixfold.fwsc</a>"""
    else:
        card = """<p>No firmware package has been published yet. SIXFOLD is a preview: try it here in the studio first.
      The package is built from source by the repository's <code>release.yml</code> workflow.</p>"""
    dl_body = f"""<h1>Download SIXFOLD</h1>
    <div class="card">{card}</div>
    <h2>Before you flash</h2>
    <ol>
      <li>Back up your FM-1's factory flash first.</li>
      <li>Connect the FM-1 over USB and run <code>python3 tools/fm1_install.py sixfold.fwsc</code>.</li>
      <li>The <a href="manual.html">manual</a> and the <a href="cheatsheet.html">cheat sheet</a> explain the controls.</li>
    </ol>"""
    (SITE / "download.html").write_text(page_shell("Download", "download", dl_body), encoding="utf-8")
    print(f"Built the SIXFOLD site in {SITE} ({len(list(SITE.iterdir()))} entries)")


if __name__ == "__main__":
    main()
