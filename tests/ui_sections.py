"""Settings page for the tests: EXPAND shows every section and every closed group at once, so that a test
can reach any setting; check_sections() tests the page as the user sees it (menu, sections, help, groups)."""
import time

UI_LANG = "en"

EXPAND = """
document.addEventListener('DOMContentLoaded', function () {
  setTimeout(function () {
    if (!document.querySelector('.sett')) return;
    var s = document.createElement('style');
    s.textContent = '.spane{display:block!important;margin-bottom:16px}.snav{position:static!important}';
    document.head.appendChild(s);
    document.querySelectorAll('details.more').forEach(function (d) { d.open = true; });
  }, 0);
});
"""


def check_sections(browser, base, check, sections, shots=None):
    """sections: {id: title of a card that must be there}; the first one opens by itself on a wide screen."""
    for width, height in ((1180, 820), (390, 844)):
        phone = width < 820
        tag = "phone" if phone else "desktop"
        ctx = browser.new_context(viewport={"width": width, "height": height})
        page = ctx.new_page()
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.goto(base + "/#settings")
        page.wait_for_selector(".sn")
        time.sleep(1.2)
        shown = "document.querySelectorAll('.spane').length ? [...document.querySelectorAll('.spane')].filter(e => e.checkVisibility()).map(e => e.id) : null"
        first = "settings-" + next(iter(sections))
        check(page.evaluate(shown) == ([] if phone else [first]), f"{tag}: " + ("the menu first" if phone else "the first section is open"))
        for sid, card in sections.items():
            if phone:
                page.goto(base + "/#settings")
                time.sleep(0.1)
            page.click(f".sn[href='#settings/{sid}']")
            time.sleep(0.25)
            check(page.evaluate(shown) == ["settings-" + sid] and page.is_visible(f".card:has(h2:text-is('{card}'))"),
                  f"{tag}: section {sid} alone, with its card")
            check(page.is_visible(".snav") != phone, f"{tag}: menu " + ("hidden" if phone else "shown") + f" in {sid}")
            check(page.evaluate("[...document.querySelectorAll('#page-settings .fh, #page-settings .desc, #page-settings .hint')]"
                                ".filter(e => e.checkVisibility() && e.textContent).length") == 0, f"{tag}: no explanation on the page in {sid}")
            check(page.evaluate("document.documentElement.scrollWidth") <= width + 2, f"{tag}: no horizontal overflow in {sid}")
            over = page.evaluate("""[...document.querySelectorAll('#page-settings .field')].filter(e => e.checkVisibility()).filter(e => {
              const l = document.createRange(); l.selectNodeContents(e.querySelector('.fl')); const a = l.getBoundingClientRect();
              return [...e.querySelector('.fc').children].some(c => { const b = c.getBoundingClientRect();
                return b.width && getComputedStyle(c).opacity !== '0' && b.left < a.right - 1 && b.right > a.left + 1 && b.top < a.bottom - 1 && b.bottom > a.top + 1; });
            }).map(e => e.querySelector('.fl').textContent)""")
            check(over == [], f"{tag}: no label under its control in {sid} {over}")
            if shots:
                page.screenshot(path=f"{shots}/settings_{tag}_{sid}.png", full_page=True)
        # help and closed groups
        page.goto(base + "/#settings/mqtt")
        time.sleep(0.3)
        field = page.locator(".field:has(.hq)").locator("visible=true").first
        check(not field.locator(".fh").is_visible(), f"{tag}: the help of a setting is closed")
        field.locator(".hq").click()
        check(field.locator(".fh").is_visible() and field.locator(".hq").get_attribute("aria-expanded") == "true", f"{tag}: and opens with its button")
        field.locator(".hq").click()
        check(not field.locator(".fh").is_visible(), f"{tag}: and closes again")
        group = page.locator("#settings-mqtt details.more").first
        check(not group.locator(".field").first.is_visible(), f"{tag}: rarely used settings closed")
        group.locator("summary").click()
        check(group.locator(".field").first.is_visible(), f"{tag}: and open with a click")
        if phone:
            page.click("#settings-mqtt .sback")
            time.sleep(0.2)
            check(page.is_visible(".snav") and page.evaluate(shown) == [], "phone: back to the menu")
        for wrong in ("/nothing", "/"):
            page.goto(base + "/#settings" + wrong)
            time.sleep(0.2)
            check(page.is_visible(".snav"), f"{tag}: #settings{wrong} shows the menu")
        check(not errors, f"{tag}: no JavaScript errors {errors}")
        ctx.close()


def firmware_file(path, model="smart-thermostat", kind="ota", lang=None, kb=200):
    """A file with the header of a real ESP-IDF image (kind: ota, factory, other) and the text of tstat_model.h."""
    import os
    data = bytearray(os.urandom(kb * 1024 + 1))
    data[0] = 0xE9 if kind != "other" else 0x50
    data[32:36] = bytes.fromhex("3254cdab" if kind == "ota" else "50000000")
    if model:
        mark = "@CoperniTherm:%s:%s:1.19.0@" % (model, lang or UI_LANG)
        data[9000:9000 + len(mark)] = mark.encode()
    with open(path, "wb") as f:
        f.write(data)
    return path
