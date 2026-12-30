"""Exercise the actual file:// host-side UI in desktop Chromium, without a host/server."""
import json
import os
from pathlib import Path
import shutil
from playwright.sync_api import sync_playwright
root = Path(__file__).resolve().parents[1]
with sync_playwright() as p:
    browser = p.chromium.launch(executable_path=os.environ.get("CHROMIUM") or shutil.which("chromium"),
                                headless=True)
    page=browser.new_page(accept_downloads=True)
    remote=[]
    page.on("request",lambda r: remote.append(r.url) if r.url.startswith(("http:","https:","ws:","wss:")) else None)
    page.goto((root/"host-check.html").as_uri())
    pad=page.locator("#pad")
    pad.click(); pad.click(button="middle"); pad.click(button="right")
    pad.hover(); page.mouse.down(); page.mouse.move(350,180,steps=5); page.mouse.up()
    pad.hover(); page.mouse.wheel(18,28)
    field=page.locator("#typing");field.click()
    page.keyboard.down("Shift");page.keyboard.press("a");page.keyboard.up("Shift")
    field.fill("private-sample")
    field.dispatch_event("compositionstart");field.dispatch_event("compositionend")
    page.click("#before");page.click("#after")
    assert field.input_value()==""
    page.select_option("#route","wan-turn")
    def export():
        with page.expect_download() as pending: page.click("#save")
        return pending.value.path().read_text(encoding="utf-8")
    raw=export();report=json.loads(raw); obs=report["observations"]
    assert "private-sample" not in raw and report["route"]=="wan-turn"
    assert obs["press"]==obs["release"]==[2,1,1] and obs["drag"]
    assert obs["wheelX"] and obs["wheelY"] and obs["keysDown"]==obs["keysUp"]>=2
    assert obs["compositionStart"]==obs["compositionEnd"]==1 and obs["inputs"]
    assert obs["before"]==obs["after"] and obs["after"]["dpr"]>0
    page.click("#reset"); result=json.loads(export())
    assert result["route"]=="unknown" and not any(result["observations"]["press"])
    assert not remote, remote
    browser.close()
print("PASS: local file, three buttons, drag, two wheel axes, key release, composition event handling, DPI snapshots, reset, export, no remote requests")
