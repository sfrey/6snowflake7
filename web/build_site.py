#!/usr/bin/env python3
"""Build the static 6 Snowflake 7 site in site/: the studio (index.html, app.js, style.css, 6snowflake7.wasm), the manual and
cheat sheet (from docs/), and a download page for the firmware (build/6snowflake7.fwsc, when it has been built)."""
import hashlib
import html
import re
import shutil
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
WEB = ROOT / "web"
DOCS = ROOT / "docs"
SITE = ROOT / "site"
REPO_URL = "https://github.com/sfrey/6snowflake7"
REL_URL = REPO_URL + "/releases/latest"
FW_URL = REL_URL + "/download/6snowflake7.fwsc"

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
.ver { font-size: 12px; color: #9fb7d9; border: 1px solid rgba(159,183,217,0.5); border-radius: 999px; padding: 1px 8px; margin-right: auto; margin-left: 8px; }
nav { display: flex; flex-wrap: wrap; gap: 14px; font-size: 14px; }
nav a { color: #bcd6f2; text-decoration: none; padding: 4px 8px; border-radius: 6px; }
nav a:hover, nav a.active { color: #fff; background: rgba(188, 214, 242, 0.14); }
main { max-width: 960px; margin: 28px auto 64px; padding: 0 20px; }
.foot { max-width: 960px; margin: -40px auto 40px; padding: 0 20px; color: #9fb3cc; font-size: 13.5px; }
.foot a { color: #96d6ff; }
h1 { font-size: 28px; margin: 0 0 12px; color: #fff; }
h2 { font-size: 20px; margin: 28px 0 10px; color: #cfe4fb; border-bottom: 1px solid rgba(255,255,255,0.1); padding-bottom: 6px; }
h3 { font-size: 16px; margin: 18px 0 8px; color: #ffc46b; }
h2, h3 { scroll-margin-top: 96px; }                       /* (a link to a heading lands below the sticky bar) */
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
blockquote { margin: 14px 0 20px; padding: 10px 14px; border-left: 4px solid #ffc46b; background: rgba(255,196,107,0.08); border-radius: 6px; }
blockquote p { margin: 0; }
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

def slug(text: str) -> str:
    return re.sub(r"[^a-z0-9]+", "-", text.lower()).strip("-")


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
            close_lists(); out.append(f'<h3 id="{slug(st[4:])}">{md_inline(st[4:])}</h3>'); i += 1; continue
        if st.startswith("## "):
            close_lists(); out.append(f'<h2 id="{slug(st[3:])}">{md_inline(st[3:])}</h2>'); i += 1; continue
        if st.startswith("# "):
            close_lists(); out.append(f"<h1>{md_inline(st[2:])}</h1>"); i += 1; continue
        def more(j):
            """the lines that carry on this paragraph or list item (a hard-wrapped source line is not a new one)"""
            parts = []
            while j < len(lines):
                t = lines[j].strip()
                if (not t or t == "---" or t.startswith(("#", "- ", "|", "```", ">")) or re.match(r"^\d+\.\s", t)):
                    break
                parts.append(t)
                j += 1
            return parts, j
        if st.startswith(">"):
            close_lists()
            parts = []
            while i < len(lines) and lines[i].strip().startswith(">"):
                parts.append(lines[i].strip()[1:].strip())
                i += 1
            out.append(f"<blockquote><p>{md_inline(' '.join(parts))}</p></blockquote>")
            continue
        if st.startswith("- "):
            if in_ol: out.append("</ol>"); in_ol = False
            if not in_ul: out.append("<ul>"); in_ul = True
            rest, i = more(i + 1)
            out.append(f"<li>{md_inline(' '.join([st[2:]] + rest))}</li>"); continue
        m_ol = re.match(r"^\d+\.\s+(.*)$", st)
        if m_ol:
            if in_ul: out.append("</ul>"); in_ul = False
            if not in_ol: out.append("<ol>"); in_ol = True
            rest, i = more(i + 1)
            out.append(f"<li>{md_inline(' '.join([m_ol.group(1)] + rest))}</li>"); continue
        close_lists()
        rest, i = more(i + 1)
        out.append(f"<p>{md_inline(' '.join([st] + rest))}</p>")
    close_lists()
    return "\n".join(out)

VERSION = "0.2"   # shown on every page (and in the manual and cheat sheet titles)


def page_shell(title: str, active: str, body: str) -> str:
    def cur(name: str) -> str:
        return ' aria-current="page"' if active == name else ""
    return f"""<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8" />
<meta name="viewport" content="width=device-width,initial-scale=1" />
<title>{html.escape(title)} — 6❄7</title>
<meta name="description" content="6 Snowflake 7 {html.escape(title.lower())}: snow-crystal music for the M-VAVE FM-1.">
<meta property="og:type" content="website">
<meta property="og:site_name" content="6❄️7">
<meta property="og:title" content="6❄️7 {html.escape(title.lower())}">
<meta name="twitter:title" content="6❄️7 {html.escape(title.lower())}">
<meta property="og:description" content="Snow-crystal music for the M-VAVE FM-1: firmware and a studio in your browser.">
<meta property="og:url" content="https://sfrey.github.io/6snowflake7/{active}.html">
<meta property="og:image" content="https://sfrey.github.io/6snowflake7/icons/social-card.png">
<meta property="og:image:width" content="1200">
<meta property="og:image:height" content="630">
<meta name="twitter:card" content="summary_large_image">
<meta name="twitter:image" content="https://sfrey.github.io/6snowflake7/icons/social-card.png">
<link rel="icon" href="icons/icon.svg" type="image/svg+xml">
<style>{DOC_CSS}</style>
</head>
<body>
<header><div class="bar">
  <a class="brand" href="index.html" aria-label="6 Snowflake 7, the studio">6❄7</a>
  <span class="ver" title="Beta: tested on the original FM-1 flash chip, designed for both">v{VERSION} beta</span>
  <nav aria-label="Site">
    <a href="index.html"{cur("home")}>Studio</a>
    <a href="manual.html"{cur("manual")}>Manual</a>
    <a href="cheatsheet.html"{cur("cheatsheet")}>Cheat sheet</a>
    <a href="download.html"{cur("download")}>Download</a>
    <a href="https://github.com/sfrey/6snowflake7">GitHub</a>
  </nav>
</div></header>
<main>{body}</main>
<footer class="foot"><p>6❄7 is free software (GPL-3.0). Source code, issues and releases: <a href="https://github.com/sfrey/6snowflake7">github.com/sfrey/6snowflake7</a>.</p></footer>
</body>
</html>
"""


def main():
    if SITE.exists():
        shutil.rmtree(SITE)
    SITE.mkdir(parents=True)
    for fn in ("index.html", "style.css", "app.js", "6snowflake7.wasm", "manifest.webmanifest", "sw.js"):
        shutil.copy2(WEB / fn, SITE / fn)
    shutil.copytree(WEB / "icons", SITE / "icons")
    shutil.copytree(WEB / "vendor", SITE / "vendor")
    if (WEB / "words").is_dir():
        shutil.copytree(WEB / "words", SITE / "words")

    manual_md = (DOCS / "MANUAL.md").read_text(encoding="utf-8")
    cheat_md = (DOCS / "CHEATSHEET.md").read_text(encoding="utf-8")
    (SITE / "manual.html").write_text(page_shell("Manual", "manual", md_to_html(manual_md)), encoding="utf-8")
    (SITE / "cheatsheet.html").write_text(page_shell("Cheat sheet", "cheatsheet", md_to_html(cheat_md)), encoding="utf-8")

    dl_body = f"""<h1>Download 6❄7 v{VERSION} beta</h1>
    <div class="card">
      <p><strong>Beta.</strong> 6❄7 has been tested on an FM-1 with the original flash chip, not yet on one with the
      newer chip, though it is designed to work with both. If you try it, back up your factory flash first, and please report what happens.</p>
      <a class="dl-btn" href="{FW_URL}">Download 6snowflake7.fwsc</a>
      <p>Identity <code>FM-1_867</code>. Built from source by GitHub Actions, with a build provenance attestation and
      SHA-256 sums on the <a href="{REL_URL}">release page</a>.</p>
    </div>
    <h2>Install</h2>
    <ol>
      <li>Back up your FM-1's factory flash.</li>
      <li>Connect the FM-1 over USB and run <code>python3 tools/fm1_install.py 6snowflake7.fwsc</code>.</li>
      <li>If an install is interrupted, hold <strong>OCT−</strong> while powering on for USB rescue mode.</li>
      <li>The <a href="manual.html">manual</a> and the <a href="cheatsheet.html">cheat sheet</a> explain the controls.</li>
    </ol>"""
    (SITE / "download.html").write_text(page_shell("Download", "download", dl_body), encoding="utf-8")
    print(f"Built the 6 Snowflake 7 site in {SITE} ({len(list(SITE.iterdir()))} entries)")


if __name__ == "__main__":
    main()
