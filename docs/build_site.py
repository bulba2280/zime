#!/usr/bin/env python3
"""Build the static documentation site from Markdown sources."""
from __future__ import annotations

import html
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parent
REPO = "https://github.com/bulba2280/zime"

PAGES = [
    {
        "source": "zime.en.md",
        "output": "index.html",
        "lang": "en",
        "title": "Zime documentation",
        "toc": "Contents",
        "labels": {
            "navigation": "Navigation",
            "tools": "Tools",
            "languages": "Languages",
            "page": "Page",
            "discussion": "Discussion",
            "read": "Read",
            "source": "View source",
            "repo": "Repository",
            "issues": "Report an issue",
            "search": "Search Zime",
            "theme": "Toggle theme",
            "site_sub": "From Zime Wiki",
            "history": "History",
            "toc_hide": "[hide]",
            "toc_show": "[show]",
            "description": "Zime documentation: a small compiled programming language with Lua-like syntax, transpiled to C23.",
            "footer": "Zime documentation. MIT license.",
            "source_file": "zime.en.md",
            "other_lang": "ru.html",
            "other_lang_label": "Русский",
            "this_lang_label": "English",
        },
    },
    {
        "source": "zime.ru.md",
        "output": "ru.html",
        "lang": "ru",
        "title": "Документация Zime",
        "toc": "Содержание",
        "labels": {
            "navigation": "Навигация",
            "tools": "Инструменты",
            "languages": "Языки",
            "page": "Статья",
            "discussion": "Обсуждение",
            "read": "Читать",
            "source": "Исходник",
            "repo": "Репозиторий",
            "issues": "Сообщить об ошибке",
            "search": "Поиск по Zime",
            "theme": "Сменить тему",
            "site_sub": "Материал из Zime Wiki",
            "history": "История",
            "toc_hide": "[скрыть]",
            "toc_show": "[показать]",
            "description": "Документация Zime: небольшой компилируемый язык с синтаксисом в духе Lua, транспилируемый в C23.",
            "footer": "Документация Zime. Лицензия MIT.",
            "source_file": "zime.ru.md",
            "other_lang": "index.html",
            "other_lang_label": "English",
            "this_lang_label": "Русский",
        },
    },
]

SECTION_IDS = {
    # English H2 headings
    "Installation": "installation",
    "Command line": "command-line",
    "Language": "language",
    "Standard library": "standard-library",
    "Building": "building",
    "C interoperability": "c-interoperability",
    "NeiroG": "neirog",
    "Examples": "examples",
    "Compiler internals": "compiler-internals",
    "Troubleshooting": "troubleshooting",
    "See also": "see-also",
    # Russian H2 headings
    "Установка": "installation",
    "Командная строка": "command-line",
    "Язык": "language",
    "Стандартная библиотека": "standard-library",
    "Сборка": "building",
    "Взаимодействие с C": "c-interoperability",
    "Примеры": "examples",
    "Устройство компилятора": "compiler-internals",
    "Решение проблем": "troubleshooting",
    "См. также": "see-also",
}

URL_MAP = {
    "zime.en.md": "index.html",
    "zime.ru.md": "ru.html",
}


def strip_inline(text: str) -> str:
    text = re.sub(r"`([^`]+)`", r"\1", text)
    text = re.sub(r"\[([^\]]+)\]\([^)]+\)", r"\1", text)
    text = text.replace("**", "").replace("\\|", "|")
    return text.strip()


def map_url(url: str) -> str:
    if url in URL_MAP:
        return URL_MAP[url]
    if url.startswith("../"):
        path = url[3:].rstrip("/")
        name = path.rsplit("/", 1)[-1]
        is_file = "." in name or name in {"LICENSE", "Makefile", "README"}
        kind = "blob" if is_file else "tree"
        return f"{REPO}/{kind}/main/{path}"
    return url


def render_inline(text: str) -> str:
    codes: list[str] = []

    def save_code(match: re.Match[str]) -> str:
        codes.append(match.group(1))
        return f"\x01{len(codes) - 1}\x02"

    text = re.sub(r"`([^`]+)`", save_code, text)
    text = html.escape(text, quote=False)
    text = re.sub(
        r"\[([^\]]+)\]\(([^)]+)\)",
        lambda m: f'<a href="{html.escape(map_url(m.group(2)))}">{m.group(1)}</a>',
        text,
    )
    text = re.sub(r"\*\*(.+?)\*\*", r"<strong>\1</strong>", text)

    def restore_code(match: re.Match[str]) -> str:
        return f"<code>{html.escape(codes[int(match.group(1))], quote=False)}</code>"

    return re.sub(r"\x01(\d+)\x02", restore_code, text)


def slugify(text: str, fallback: str) -> str:
    slug = re.sub(r"[^a-z0-9]+", "-", text.lower()).strip("-")
    return slug or fallback


def split_table_row(line: str) -> list[str]:
    inner = line.strip()
    if inner.startswith("|"):
        inner = inner[1:]
    if inner.endswith("|") and not inner.endswith("\\|"):
        inner = inner[:-1]
    cells = re.split(r"(?<!\\)\|", inner)
    return [cell.replace("\\|", "|").strip() for cell in cells]


def render_markdown(source: str, lang: str) -> tuple[str, list[tuple[int, str, str]]]:
    lines = source.splitlines()
    out: list[str] = []
    headings: list[tuple[int, str, str]] = []
    counters = {"h2": 0, "h3": 0, "h4": 0}
    current_h2 = "section"
    toc_marker = "<!--TOC-->"
    toc_placed = False

    def ensure_toc() -> None:
        nonlocal toc_placed
        if counters["h2"] > 0 and not toc_placed:
            out.append(toc_marker)
            toc_placed = True

    i = 0
    while i < len(lines):
        line = lines[i]

        if line.startswith("```"):
            info = line[3:].strip()
            code_lines: list[str] = []
            i += 1
            while i < len(lines) and not lines[i].startswith("```"):
                code_lines.append(lines[i])
                i += 1
            i += 1
            cls = f' class="language-{html.escape(info)}"' if info else ""
            out.append(
                f'<pre class="code"><code{cls}>'
                f'{html.escape(chr(10).join(code_lines), quote=False)}</code></pre>'
            )
            continue

        if not line.strip():
            i += 1
            continue

        heading = re.match(r"^(#{1,4})\s+(.*)$", line)
        if heading:
            level = len(heading.group(1))
            title = heading.group(2).strip()
            plain = strip_inline(title)
            if level == 1:
                hid = "top"
            elif level == 2:
                counters["h2"] += 1
                counters["h3"] = 0
                ensure_toc()
                current_h2 = SECTION_IDS.get(plain, f"section-{counters['h2']}")
                hid = current_h2
            elif level == 3:
                counters["h3"] += 1
                counters["h4"] = 0
                fallback = f"sub-{counters['h3']}"
                hid = f"{current_h2}-{slugify(plain, fallback)}"
            else:
                counters["h4"] += 1
                fallback = f"sub-{counters['h3']}-{counters['h4']}"
                hid = f"{current_h2}-{slugify(plain, fallback)}"
            headings.append((level, hid, plain))
            out.append(f'<h{level} id="{hid}">{render_inline(title)}</h{level}>')
            i += 1
            continue

        if line.startswith("|"):
            ensure_toc()
            table_lines: list[str] = []
            while i < len(lines) and lines[i].startswith("|"):
                table_lines.append(lines[i])
                i += 1
            if len(table_lines) >= 2 and re.match(r"^\|\s*:?-{3,}", table_lines[1]):
                headers = split_table_row(table_lines[0])
                body = [split_table_row(row) for row in table_lines[2:]]
                cells = "".join(f"<th>{render_inline(cell)}</th>" for cell in headers)
                rows = []
                for row in body:
                    row += [""] * (len(headers) - len(row))
                    tds = "".join(
                        f"<td>{render_inline(cell)}</td>" for cell in row[: len(headers)]
                    )
                    rows.append(f"<tr>{tds}</tr>")
                out.append(
                    f'<div class="table-wrap"><table class="wikitable">'
                    f"<thead><tr>{cells}</tr></thead>"
                    f"<tbody>{''.join(rows)}</tbody></table></div>"
                )
            else:
                out.append(f"<p>{render_inline(' '.join(table_lines))}</p>")
            continue

        list_match = re.match(r"^(\*|-|\d+\.)\s+(.*)$", line)
        if list_match:
            ensure_toc()
            ordered = list_match.group(1)[0].isdigit()
            items: list[str] = []
            while i < len(lines):
                item = re.match(r"^(\*|-|\d+\.)\s+(.*)$", lines[i])
                if item:
                    items.append(item.group(2))
                    i += 1
                    continue
                if (
                    items
                    and lines[i].startswith(("  ", "\t"))
                    and lines[i].strip()
                    and not lines[i].startswith("    ")
                ):
                    items[-1] += " " + lines[i].strip()
                    i += 1
                    continue
                break
            tag = "ol" if ordered else "ul"
            lis = "".join(f"<li>{render_inline(item)}</li>" for item in items)
            out.append(f"<{tag}>{lis}</{tag}>")
            continue

        if line.startswith("> "):
            quote_lines: list[str] = []
            while i < len(lines) and lines[i].startswith("> "):
                quote_lines.append(lines[i][2:])
                i += 1
            out.append(f"<blockquote><p>{render_inline(' '.join(quote_lines))}</p></blockquote>")
            continue

        if line.strip() in {"---", "***"}:
            out.append("<hr>")
            i += 1
            continue

        ensure_toc()
        paragraph = [line.strip()]
        i += 1
        while i < len(lines) and lines[i].strip():
            nxt = lines[i]
            if (
                nxt.startswith(("```", "|", "> ", "#"))
                or re.match(r"^(\*|-|\d+\.)\s+", nxt)
                or nxt.strip() in {"---", "***"}
            ):
                break
            paragraph.append(nxt.strip())
            i += 1
        out.append(f"<p>{render_inline(' '.join(paragraph))}</p>")

    body = "\n".join(out)
    h2 = [(hid, title) for level, hid, title in headings if level == 2]
    toc_items: list[str] = []
    idx = 0
    while idx < len(headings):
        level, hid, title = headings[idx]
        if level != 2:
            idx += 1
            continue
        children: list[tuple[str, str]] = []
        j = idx + 1
        while j < len(headings) and headings[j][0] == 3:
            children.append((headings[j][1], headings[j][2]))
            j += 1
        child_html = ""
        if children:
            child_html = '<ol class="toc-sub">' + "".join(
                f'<li><a href="#{cid}">{html.escape(ctitle)}</a></li>'
                for cid, ctitle in children
            ) + "</ol>"
        toc_items.append(
            f'<li class="toc-h2"><a href="#{hid}">{html.escape(title)}</a>{child_html}</li>'
        )
        idx = j
    body = body.replace(toc_marker, f"<!--TOC:{len(toc_items)}-->", 1)
    return body, headings


def build_page(page: dict) -> tuple[str, list[tuple[str, str]]]:
    source = (ROOT / page["source"]).read_text(encoding="utf-8")
    lang = page["lang"]
    labels = page["labels"]
    body, headings = render_markdown(source, lang)
    h2 = [(hid, title) for level, hid, title in headings if level == 2]
    h3 = {}
    current = None
    for level, hid, title in headings:
        if level == 2:
            current = hid
            h3[current] = []
        elif level == 3 and current:
            h3[current].append((hid, title))

    toc_items = []
    idx = 0
    for level, hid, title in headings:
        if level != 2:
            continue
        children = "".join(
            f'<li><a href="#{cid}">{html.escape(ctitle)}</a></li>'
            for cid, ctitle in h3.get(hid, [])
        )
        sub = f'<ol class="toc-sub">{children}</ol>' if children else ""
        toc_items.append(f'<li><a href="#{hid}">{html.escape(title)}</a>{sub}</li>')
    toc_title = page["toc"]
    toc_html = (
        f'<nav class="toc" aria-label="{toc_title}">'
        f'<div class="toc-head"><span class="toc-title">{toc_title}</span>'
        f'<button class="toc-toggle" type="button" aria-expanded="true" '
        f'data-hide="{labels["toc_hide"]}" data-show="{labels["toc_show"]}">'
        f'{labels["toc_hide"]}</button></div>'
        f'<ol>{"".join(toc_items)}</ol></nav>'
    )
    body = re.sub(r"<!--TOC:\d+-->", lambda _: toc_html, body, count=1)
    body = body.replace(
        '<h1 id="top">Zime</h1>',
        f'<h1 id="top">Zime</h1>\n<div class="site-sub">{labels["site_sub"]}</div>',
        1,
    )

    sidebar_links = "".join(
        f'<li><a href="#{hid}">{html.escape(title)}</a></li>' for hid, title in h2
    )
    source_url = f"{REPO}/blob/main/docs/{labels['source_file']}"
    title_text = page["title"]
    html_lang = "ru" if lang == "ru" else "en"

    document = f"""<!DOCTYPE html>
<html lang="{html_lang}" data-theme="dark">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{html.escape(title_text)}</title>
<meta name="description" content="{html.escape(labels['description'])}">
<link rel="icon" href="assets/favicon.svg" type="image/svg+xml">
<script>
try {{
  var theme = localStorage.getItem("zime.theme");
  if (theme === "light" || theme === "dark") document.documentElement.dataset.theme = theme;
}} catch (error) {{}}
</script>
<link rel="stylesheet" href="assets/theme.css">
</head>
<body>
<header class="topbar">
  <nav class="tabs tabs-left" aria-label="{labels['page']}">
    <a class="tab active" href="#">{labels['page']}</a>
    <a class="tab" href="{REPO}/issues">{labels['discussion']}</a>
  </nav>
  <div class="search-box">
    <svg class="search-icon" viewBox="0 0 24 24" aria-hidden="true"><circle cx="11" cy="11" r="7"/><path d="m20 20-4-4"/></svg>
    <input id="site-search" type="search" placeholder="{labels['search']}" aria-label="{labels['search']}" autocomplete="off">
    <div id="search-results" class="search-results" hidden></div>
  </div>
  <div class="topbar__right">
    <nav class="tabs" aria-label="{labels['source']}">
      <a class="tab active" href="#">{labels['read']}</a>
      <a class="tab" href="{source_url}">{labels['source']}</a>
      <a class="tab" href="{REPO}/commits/main/docs/{labels['source_file']}">{labels['history']}</a>
    </nav>
    <button id="theme-toggle" class="icon-btn" type="button" aria-label="{labels['theme']}" title="{labels['theme']}">
      <svg class="icon-sun" viewBox="0 0 24 24" aria-hidden="true"><circle cx="12" cy="12" r="4"/><path d="M12 2v2m0 16v2M4.9 4.9l1.4 1.4m11.4 11.4 1.4 1.4M2 12h2m16 0h2M4.9 19.1l1.4-1.4m11.4-11.4 1.4-1.4"/></svg>
      <svg class="icon-moon" viewBox="0 0 24 24" aria-hidden="true"><path d="M20 14.5A8 8 0 1 1 9.5 4a6.5 6.5 0 0 0 10.5 10.5Z"/></svg>
    </button>
  </div>
</header>
<div class="layout">
  <aside class="sidebar">
    <div class="sidebar-logo">
      <a class="logo-link" href="{page['output']}" aria-label="Zime">
        <img class="logo-dark" src="assets/zime-white.svg" alt="" width="46" height="46">
        <img class="logo-light" src="assets/zime.svg" alt="" width="46" height="46">
      </a>
      <div class="logo-text">
        <a class="logo-title" href="{page['output']}">Zime</a>
        <div class="logo-sub">Zime Wiki</div>
      </div>
    </div>
    <nav class="sidebar-nav" aria-label="{labels['navigation']}">
      <h3>{labels['navigation']}</h3>
      <ul>{sidebar_links}</ul>
    </nav>
    <nav class="sidebar-nav" aria-label="{labels['tools']}">
      <h3>{labels['tools']}</h3>
      <ul>
        <li><a href="{source_url}">{labels['source']}</a></li>
        <li><a href="{REPO}">{labels['repo']}</a></li>
        <li><a href="{REPO}/issues">{labels['issues']}</a></li>
      </ul>
    </nav>
    <nav class="sidebar-nav" aria-label="{labels['languages']}">
      <h3>{labels['languages']}</h3>
      <ul>
        <li><a href="{page['output']}"><strong>{labels['this_lang_label']}</strong></a></li>
        <li><a href="{labels['other_lang']}">{labels['other_lang_label']}</a></li>
      </ul>
    </nav>
  </aside>
  <main class="page">
    <article class="content">
{body}
    </article>
    <footer class="footer">{labels['footer']}</footer>
  </main>
</div>
<script src="assets/site.js"></script>
</body>
</html>
"""
    return document, h2


def main() -> None:
    for page in PAGES:
        document, _ = build_page(page)
        (ROOT / page["output"]).write_text(document, encoding="utf-8")
        print(f"built {page['output']} from {page['source']}")


if __name__ == "__main__":
    main()
