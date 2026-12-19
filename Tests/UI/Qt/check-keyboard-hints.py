#!/usr/bin/env python3
"""Exercise the actual Hub hint script in a local document using Ladybird's renderer."""

import argparse
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("browser", type=Path)
    args = parser.parse_args()
    script_header = Path(__file__).resolve().parents[3] / "Services/Hub/VimLinkHints.h"
    script = script_header.read_text().split('auto show_vim_link_hints_script = ', 1)[1].split('R"js(', 1)[1].split(')js"', 1)[0]
    caret = script_header.read_text().split('auto keyboard_caret_script = ', 1)[1].split('R"js(', 1)[1].split(')js"', 1)[0]
    fixture = """<!doctype html><meta charset=utf-8>
<a href="#destination">Open</a>
<input type="email" id="email"><input type="password" id="password">
<div contenteditable id="editor">Editor</div>
<input type="text" hidden><input type="text" disabled>
<div role="checkbox" id="rolebox" onclick="this.textContent='checked'">toggle</div>
<div role="radio" id="roleradio" onclick="this.textContent='selected'">pick</div>
<pre id="out"></pre>
<script>
const show = SCRIPT;
const caret = CARET;
const state = Symbol.for("ladybird.vimLinkHints");
const results = [];
function check(condition, name) {
    if (!condition) throw new Error(name);
    results.push(name);
}
try {
    show('t', false);
    check(document[state].select('aa') === location.href + '#destination', 'link');
    for (const [label, id] of [['as','email'], ['ad','password'], ['af','editor']]) {
        show('f', false);
        check(document[state].select(label) === undefined && document.activeElement.id === id, id);
    }
    for (const [label, id, result] of [['ag', 'rolebox', 'checked'], ['ah', 'roleradio', 'selected']]) {
        show('f', false);
        document[state].select(label);
        check(document.getElementById(id).textContent === result, id);
    }
    show('e', false);
    document[state].select('aa');
    check(document.activeElement.id === 'email', 'inputs-only');
    document.getElementById('password').focus();
    show('a', false);
    check(document.activeElement.id === 'email' && !document[state], 'first-input');
    const image = document.createElement('img');
    image.src = 'image.png';
    image.width = image.height = 40;
    document.body.append(image);
    show('i', false);
    check(document[state].select('aa') === image.src, 'image');
    show('f', false);
    const anchor = document.querySelector('a');
    anchor.addEventListener('mouseover', () => anchor.dataset.hovered = 'yes');
    show('h', false);
    document[state].select('aa');
    check(anchor.dataset.hovered === 'yes', 'hover');
    document.activeElement.blur();
    getSelection().removeAllRanges();
    caret('v'.charCodeAt(0), 0);
    caret('l'.charCodeAt(0), 1);
    check(getSelection().toString() === 'O', 'caret');
    show('f', false);
    anchor.removeAttribute('href');
    check(document[state].select('aa') === undefined, 'stale-link');
    out.textContent = 'PASS ' + results.join(' ');
} catch (err) {
    out.textContent = 'FAIL ' + err.message;
}
</script>""".replace("SCRIPT", script).replace("CARET", caret)
    with tempfile.TemporaryDirectory(prefix="ladybird-keyboard-hints-") as directory:
        page = Path(directory) / "index.html"
        page.write_text(fixture)
        run = subprocess.run(
            [str(args.browser.resolve()), "--headless=text", "--temporary-profile", page.as_uri()],
            capture_output=True, text=True, timeout=60, check=True,
        )
        if "PASS link email password editor rolebox roleradio inputs-only first-input image hover caret stale-link" not in run.stdout:
            raise SystemExit(f"Hint checks failed\n{run.stdout}\n{run.stderr}")
        print("PASS link, email, password, contenteditable, ARIA checkbox/radio, inputs-only, first input, image, hover, caret, changed link")


if __name__ == "__main__":
    main()
