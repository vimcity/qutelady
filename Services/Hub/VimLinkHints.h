/*
 * Copyright (c) 2026-present, the Ladybird developers.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/StringView.h>

namespace Hub {

inline constexpr auto keyboard_caret_script = R"js(
((code, extend) => {
    const sel = getSelection();
    if (!sel || !document.body) return;
    // Collapsing a selection inside the last editor can focus it again and steal caret mode.
    const editable = node => {
        const element = node?.nodeType === Node.ELEMENT_NODE ? node : node?.parentElement;
        return element?.isContentEditable || element?.closest('input, textarea, select');
    };
    if (editable(sel.focusNode) || editable(sel.anchorNode)) sel.removeAllRanges();
    if (!sel.rangeCount) {
        const walker = document.createTreeWalker(document.body, NodeFilter.SHOW_TEXT);
        for (let node; (node = walker.nextNode());) {
            if (!node.data.trim() || editable(node)) continue;
            const range = document.createRange();
            range.selectNodeContents(node);
            const rect = range.getBoundingClientRect();
            if (rect.width && rect.bottom > 0 && rect.top < innerHeight) {
                sel.collapse(node, 0);
                break;
            }
        }
    }
    if (!sel.rangeCount) return;
    const key = String.fromCharCode(code);
    if (key === 'o') {
        sel.setBaseAndExtent(sel.focusNode, sel.focusOffset, sel.anchorNode, sel.anchorOffset);
        return;
    }
    if (key === 'v') {
        sel.collapseToEnd();
        return;
    }
    if (key === 'V') {
        sel.modify('move', 'backward', 'lineboundary');
        sel.modify('extend', 'forward', 'lineboundary');
        return;
    }
    const granularity = {h:'character', l:'character', j:'line', k:'line', e:'word', w:'word', b:'word',
        '0':'lineboundary', '$':'lineboundary', g:'documentboundary', G:'documentboundary',
        '[':'paragraph', ']':'paragraph', '{':'paragraphboundary', '}':'paragraphboundary'}[key];
    if (granularity)
        sel.modify(extend ? 'extend' : 'move', 'hkb0g[{'.includes(key) ? 'backward' : 'forward', granularity);
})
)js"sv;

inline constexpr auto show_vim_link_hints_script = R"js(
((action, browserPage, bg, fg, size) => {
    const hex = value => '#' + (value & 0xffffff).toString(16).padStart(6, '0');
    const inputsOnly = action === 'e' || action === 'a';
    const imagesOnly = action === 'i' || action === 'j';
    const includeFields = action === 'f' || inputsOnly;
    const stateKey = Symbol.for('ladybird.vimLinkHints');
    document[stateKey]?.cancel();
    if (!document.documentElement)
        return;

    const alphabet = 'asdfghjklqwertyuiopzxcvbnm';
    const width = window.innerWidth;
    const height = window.innerHeight;
    const entries = new Map();
    const host = document.createElement('div');
    host.style.cssText = 'all: initial !important; position: fixed !important; inset: 0 !important; z-index: 2147483647 !important; pointer-events: none !important;';
    const overlay = host.attachShadow({mode: 'closed'});

    const textInputTypes = new Set(['text', 'search', 'url', 'tel', 'email', 'password']);
    function isEditable(element) {
        if (element.localName === 'input')
            return textInputTypes.has(element.type) && !element.matches(':disabled, [readonly]');
        if (element.localName === 'textarea')
            return !element.matches(':disabled, [readonly]');
        return element.isContentEditable && !element.parentElement?.isContentEditable;
    }

    const includeControls = includeFields || browserPage;
    const controls = 'button, select, summary, label, input[type=checkbox], input[type=radio], input[type=button], input[type=submit], input[type=reset], [role=button], [role=checkbox], [role=radio], [role=tab], [role=switch]';
    const linkProtocols = new Set(['http:', 'https:', 'file:']);
    function isCandidate(element) {
        if (imagesOnly) {
            const source = URL.parse(element.currentSrc || element.src);
            return element.localName === 'img' && source && linkProtocols.has(source.protocol);
        }
        if (inputsOnly)
            return isEditable(element);
        if (includeFields && isEditable(element))
            return true;
        if (element.matches('a[href]'))
            return linkProtocols.has(element.protocol) || (browserPage && element.protocol === 'about:');
        if (!includeControls || !element.matches(controls) || element.matches(':disabled, [aria-disabled=true]'))
            return false;
        if (element.localName === 'label') {
            const control = element.control;
            return control?.matches('input[type=checkbox], input[type=radio]')
                && !control.matches(':disabled, [aria-disabled=true]') && !visiblePosition(control);
        }
        return true;
    }

    function visiblePosition(link) {
        if (!link.isConnected || !isCandidate(link))
            return null;
        if (getComputedStyle(link).visibility !== 'visible' || !link.checkVisibility({opacityProperty: true}))
            return null;
        for (const rect of link.getClientRects()) {
            const left = Math.max(rect.left, 0);
            const top = Math.max(rect.top, 0);
            const right = Math.min(rect.right, width);
            const bottom = Math.min(rect.bottom, height);
            if (left >= right || top >= bottom)
                continue;
            const hit = document.elementFromPoint((left + right) / 2, (top + bottom) / 2);
            if (link.contains(hit))
                return {left, top};
        }
        return null;
    }

    let selector = 'a[href]';
    if (includeControls)
        selector += ', ' + controls;
    if (includeFields)
        selector += ', input, textarea, [contenteditable]';
    if (inputsOnly)
        selector = 'input, textarea, [contenteditable]';
    if (imagesOnly)
        selector = 'img[src], img[srcset]';
    for (const link of document.querySelectorAll(selector)) {
        const index = entries.size;
        if (index >= alphabet.length ** 2)
            break;
        const position = visiblePosition(link);
        if (!position)
            continue;

        if (action === 'a') {
            link.focus({preventScroll: true});
            return;
        }
        const code = alphabet[Math.floor(index / alphabet.length)] + alphabet[index % alphabet.length];
        const label = document.createElement('span');
        label.textContent = code;
        label.style.cssText = 'position: absolute; color: #211804; background: #ffda68; border: 1px solid #533b0b; border-radius: 3px; padding: 1px 3px; font: bold 13px monospace;';
        if (size) {
            label.style.color = hex(fg);
            label.style.background = hex(bg);
            label.style.font = 'bold ' + size + 'px "JetBrains Mono", monospace';
        }
        label.style.left = Math.max(0, Math.min(position.left, width - (size ? size * 2 + 8 : 26))) + 'px';
        label.style.top = Math.max(0, Math.min(position.top, height - (size ? size * 1.6 + 4 : 20))) + 'px';
        overlay.append(label);
        entries.set(code, {link, label});
    }

    if (action === 'a')
        return;
    const status = document.createElement('span');
    status.style.cssText = 'position: absolute; right: 12px; bottom: 12px; padding: 5px 8px; background: #201a10; color: #fff; border-radius: 4px; font: 13px sans-serif;';
    const prompt = {
        f: 'Select item',
        h: 'Send hover events',
        e: 'Focus input',
        i: 'Open image',
        j: 'Open image in tab',
        w: 'Open link in window',
        y: 'Copy link',
        o: 'Edit link',
        q: 'Edit link for new tab',
        d: 'Download link',
        r: 'Open background tabs',
        z: 'Open windows',
        t: 'Open link in new tab',
        b: 'Open link in background tab',
    }[action];
    const empty = includeFields || browserPage ? 'No visible items' : 'No visible links';
    const initialStatus = (entries.size ? prompt : empty) + ' · Esc to cancel';
    status.textContent = initialStatus;
    overlay.append(status);

    function cancel() {
        window.removeEventListener('pagehide', cancel);
        host.remove();
        delete document[stateKey];
    }

    document[stateKey] = {
        cancel,
        filter(prefix) {
            for (const [code, {label}] of entries)
                label.hidden = !code.startsWith(prefix);
            status.textContent = prefix ? prompt + ': ' + prefix : initialStatus;
        },
        select(code) {
            const link = entries.get(code)?.link;
            cancel();
            if (!link || !visiblePosition(link))
                return undefined;
            if (action === 'h') {
                const rect = link.getBoundingClientRect();
                for (const type of ['mouseover', 'mouseenter', 'mousemove'])
                    link.dispatchEvent(new MouseEvent(type, {bubbles: type !== 'mouseenter', clientX: rect.x, clientY: rect.y, view: window}));
                return undefined;
            }
            if (imagesOnly)
                return link.currentSrc || link.src;
            if ((includeFields && isEditable(link)) || link.localName === 'select') {
                link.focus({preventScroll: true});
                return undefined;
            }
            if (link.matches('a[href]') && linkProtocols.has(link.protocol))
                return link.href;
            // Controls activate in the current page without a Hub navigation.
            link.click();
            return undefined;
        },
    };

    window.addEventListener('pagehide', cancel, {once: true});
    document.documentElement.append(host);
})
)js"sv;

}
