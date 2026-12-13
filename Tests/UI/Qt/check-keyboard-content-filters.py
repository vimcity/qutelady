#!/usr/bin/env python3
"""Exercise the YouTube CSS rules on local pages using a disposable Ladybird profile."""

import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import subprocess
import tempfile
from threading import Thread


class QuietHandler(SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("browser", type=Path)
    browser = parser.parse_args().browser.resolve()
    rules = (Path(__file__).resolve().parents[3] / "Documentation/Examples/youtube-declutter.txt").read_text()
    test_rules = rules.replace("www.youtube.com,m.youtube.com##", "localhost##")
    with tempfile.TemporaryDirectory(prefix="ladybird-filter-test-") as temp:
        root = Path(temp)
        site = root / "site"
        site.mkdir()
        (site / "index.html").write_text("""<!doctype html><meta charset=utf-8>
            <div id="comments">comments</div>
            <ytd-browse page-subtype="home"><ytd-rich-grid-renderer id="feed">home</ytd-rich-grid-renderer></ytd-browse>
            <ytd-browse page-subtype="channel"><ytd-rich-grid-renderer id="channel">channel</ytd-rich-grid-renderer></ytd-browse>
            <pre id="result"></pre><script>
            addEventListener('load', () => {
                const hidden = id => getComputedStyle(document.getElementById(id)).display === 'none';
                const scoped = location.hostname === 'localhost';
                const added = document.createElement('ytd-comments');
                document.body.append(added);
                const pass = hidden('comments') === scoped && hidden('feed') === scoped && !hidden('channel')
                    && (getComputedStyle(added).display === 'none') === scoped;
                result.textContent = pass ? 'checked-' + location.hostname : 'incorrect-visibility';
            });
            </script>""")
        profile = root / "profile"
        config = profile / "config"
        config.mkdir(parents=True)
        (config / "Settings.json").write_text(json.dumps({
            "firstRunComplete": True,
            "backgroundNetworking": {"enabled": False},
            "contentBlockers": {"enabled": True, "customFilters": test_rules},
        }))
        with ThreadingHTTPServer(("127.0.0.1", 0), partial(QuietHandler, directory=site)) as server:
            worker = Thread(target=server.serve_forever, daemon=True)
            worker.start()
            try:
                for host in ("localhost", "127.0.0.1"):
                    url = f"http://{host}:{server.server_port}/"
                    run = subprocess.run([str(browser), f"--profile-path={profile}", "--headless=text", url],
                                         check=True, capture_output=True, text=True, timeout=40)
                    if f"checked-{host}" not in run.stdout:
                        raise SystemExit(f"Filter fixture failed for {host}: {run.stdout} {run.stderr}")
                # Check that a document-only rule blocks a direct navigation without
                # blocking a different hostname served by the very same server.
                settings = json.loads((config / "Settings.json").read_text())
                settings["contentBlockers"]["customFilters"] = test_rules + "\n! Ladybird Keyboard site localhost\n||localhost^$document\n"
                (config / "Settings.json").write_text(json.dumps(settings))
                for host, expected in (("localhost", "Request was blocked"), ("127.0.0.1", "checked-127.0.0.1")):
                    url = f"http://{host}:{server.server_port}/?blocked-test"
                    run = subprocess.run([str(browser), f"--profile-path={profile}", "--headless=text", url],
                                         check=True, capture_output=True, text=True, timeout=40)
                    if expected not in run.stdout:
                        raise SystemExit(f"Domain filter failed for {host}: {run.stdout}")
                print("PASS native document blocking and unrelated hostname")
            finally:
                server.shutdown()
                worker.join()
    print("PASS native cosmetic filters on matching host, dynamic elements, channel feed and unrelated host")


if __name__ == "__main__":
    main()
