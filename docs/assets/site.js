(function () {
  "use strict";

  const root = document.documentElement;
  const themeButton = document.getElementById("theme-toggle");

  function setTheme(value) {
    root.dataset.theme = value;
    try {
      localStorage.setItem("zime.theme", value);
    } catch (error) {}
  }

  try {
    const saved = localStorage.getItem("zime.theme");
    if (saved === "light" || saved === "dark") root.dataset.theme = saved;
  } catch (error) {}

  if (themeButton) {
    themeButton.addEventListener("click", function () {
      setTheme(root.dataset.theme === "light" ? "dark" : "light");
    });
  }

  document.addEventListener("keydown", function (event) {
    if (event.altKey && event.key.toLowerCase() === "t") {
      event.preventDefault();
      setTheme(root.dataset.theme === "light" ? "dark" : "light");
    }
  });

  const tocToggle = document.querySelector(".toc-toggle");
  const tocList = document.querySelector(".toc > ol");
  if (tocToggle && tocList) {
    tocToggle.addEventListener("click", function () {
      const expanded = tocToggle.getAttribute("aria-expanded") !== "false";
      const next = !expanded;
      tocToggle.setAttribute("aria-expanded", String(next));
      tocList.hidden = !next;
      tocToggle.textContent = next ? tocToggle.dataset.hide : tocToggle.dataset.show;
    });
  }

  const input = document.getElementById("site-search");
  const panel = document.getElementById("search-results");
  const content = document.querySelector(".content");
  if (!input || !panel || !content) return;

  const lang = root.lang || "en";
  const text = lang === "ru"
    ? { results: "Найдено:", none: "Ничего не найдено", more: "показаны первые результаты", section: "раздел" }
    : { results: "Results:", none: "Nothing found", more: "showing top results", section: "section" };

  const entries = [];
  let heading = {
    id: "top",
    title: content.querySelector("h1")?.textContent.trim() || document.title,
  };

  const nodes = content.querySelectorAll("h2[id], h3[id], h4[id], p, li, pre");
  for (const node of nodes) {
    if (node.closest("pre") && node.tagName !== "PRE") continue;
    if (node.closest(".toc")) continue;
    const raw = node.textContent.replace(/\s+/g, " ").trim();
    if (!raw) continue;
    if (/^H[234]$/.test(node.tagName)) {
      heading = { id: node.id, title: raw };
      entries.push({ id: node.id, title: raw, text: raw, heading: true });
    } else if (node.tagName === "LI" && node.querySelector("li")) {
      continue;
    } else {
      entries.push({ id: heading.id, title: heading.title, text: raw });
    }
  }

  function snippet(value, terms) {
    const lower = value.toLowerCase();
    let pos = -1;
    for (const term of terms) {
      const idx = lower.indexOf(term);
      if (idx >= 0 && (pos < 0 || idx < pos)) pos = idx;
    }
    if (pos < 0) pos = 0;
    const start = Math.max(0, pos - 48);
    const end = Math.min(value.length, pos + 110);
    return (start > 0 ? "..." : "") + value.slice(start, end) + (end < value.length ? "..." : "");
  }

  function render(query) {
    const terms = query.toLowerCase().split(/\s+/).filter(Boolean);
    if (!terms.length) {
      panel.hidden = true;
      panel.replaceChildren();
      return;
    }

    const matches = [];
    for (const entry of entries) {
      const haystack = (entry.title + " " + entry.text).toLowerCase();
      if (!terms.every(function (term) { return haystack.includes(term); })) continue;
      let score = 0;
      const title = entry.title.toLowerCase();
      for (const term of terms) {
        if (title.includes(term)) score += 4;
        if (entry.heading) score += 2;
      }
      matches.push({ entry, score });
    }
    matches.sort(function (a, b) { return b.score - a.score; });

    panel.replaceChildren();
    const head = document.createElement("div");
    head.className = "search-head";
    head.textContent = text.results + " " + matches.length +
      (matches.length > 12 ? " | " + text.more : "");
    panel.appendChild(head);

    if (!matches.length) {
      const empty = document.createElement("div");
      empty.className = "no-results";
      empty.textContent = text.none;
      panel.appendChild(empty);
    } else {
      for (const match of matches.slice(0, 12)) {
        const link = document.createElement("a");
        link.href = "#" + match.entry.id;
        const title = document.createElement("span");
        title.className = "result-title";
        title.textContent = match.entry.title;
        const body = document.createElement("span");
        body.className = "result-snippet";
        body.textContent = match.entry.heading ? text.section : snippet(match.entry.text, terms);
        link.append(title, body);
        link.addEventListener("click", function () {
          panel.hidden = true;
          input.blur();
        });
        panel.appendChild(link);
      }
    }
    panel.hidden = false;
  }

  input.addEventListener("input", function () { render(input.value); });
  input.addEventListener("focus", function () { if (input.value.trim()) render(input.value); });
  input.addEventListener("keydown", function (event) {
    if (event.key === "Escape") {
      input.value = "";
      panel.hidden = true;
      input.blur();
    } else if (event.key === "Enter") {
      const first = panel.querySelector("a");
      if (first) {
        event.preventDefault();
        window.location.hash = first.getAttribute("href");
        panel.hidden = true;
        input.blur();
      }
    }
  });

  document.addEventListener("click", function (event) {
    if (!panel.hidden && !panel.contains(event.target) && event.target !== input) {
      panel.hidden = true;
    }
  });

  document.addEventListener("keydown", function (event) {
    if ((event.ctrlKey || event.metaKey) && event.key.toLowerCase() === "k") {
      event.preventDefault();
      input.focus();
      input.select();
    }
  });
})();
