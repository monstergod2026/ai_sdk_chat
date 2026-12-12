"use strict";

const byId = (id) => document.getElementById(id);
const compact = window.matchMedia("(max-width:760px)");
function modelName(id) {
    if (id === "deepseek_chat" || id === "sensenova-6.8-flash") return "商汤 SenseNova 6.8 Flash";
    if (id === "qwen3.5:2b-q4_K_M") return "Qwen 3.5 · 2B";
    return id;
}

function icon(id) {
    const svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
    const use = document.createElementNS(svg.namespaceURI, "use");
    use.setAttribute("href", "#" + id);
    svg.append(use);
    return svg;
}
const modelList = byId("models");
const messageList = byId("messages");
const input = byId("message");
const form = byId("composer");
const dateFormat = new Intl.DateTimeFormat("zh-CN", { dateStyle: "short", timeStyle: "short" });

let sessions = [];
let currentSession = null;
let sending = false;
let historyRequest = 0;
let loadingHistory = false;

function showStatus(text = "", error = false) {
    byId("status").textContent = text;
    byId("status").classList.toggle("error", error);
}

function reportError(error) {
    showStatus(error.message, true);
}

async function requestJson(path, method = "GET", data) {
    const options = { method };
    if (data !== undefined) {
        options.body = JSON.stringify(data);
        options.headers = { "Content-Type": "application/json" };
    }
    const response = await fetch(path, options);
    const result = await response.json();
    if (!response.ok || !result.success) {
        throw new Error(result.message || "请求失败");
    }
    return result.data;
}

function make(tag, text, className) {
    const item = document.createElement(tag);
    if (text !== undefined) item.textContent = text;
    if (className) item.className = className;
    return item;
}

function renderSessions() {
    const list = byId("sessions");
    list.replaceChildren();
    const filter = byId("filter").value.trim().toLowerCase();
    for (const session of sessions) {
        if (!(session.first_user_message + " " + modelName(session.model)).toLowerCase().includes(filter)) continue;
        const row = make("div", undefined, "session");
        row.classList.toggle("active", currentSession?.id === session.id);
        const open = make("button", undefined, "session-title");
        open.append(make("strong", session.first_user_message || "新对话"),
            make("small", modelName(session.model)));
        open.title = dateFormat.format(session.updated_at * 1000);
        open.disabled = sending;
        open.addEventListener("click", () => openSession(session).catch(reportError));

        const remove = make("button", undefined, "remove");
        remove.append(icon("trash"));
        remove.disabled = sending;
        remove.title = "删除对话";
        remove.setAttribute("aria-label", "删除对话");
        remove.addEventListener("click", () => removeSession(session).catch(reportError));
        row.append(open, remove);
        list.append(row);
    }
    if (!list.childElementCount) list.append(make("p", filter ? "没有匹配的对话" : "还没有历史对话", "hint"));
}

async function loadSessions() {
    sessions = await requestJson("/api/sessions");
    renderSessions();
}

function selectSession(session) {
    currentSession = session;
    loadingHistory = false;
    document.body.classList.remove("drawer");
    byId("chat").classList.toggle("welcome", !session);
    byId("title").textContent = session?.first_user_message || "新对话";
    byId("chat-model").textContent = session ? modelName(session.model) : "";
    byId("model-caption").textContent = "Enter 发送 · Shift + Enter 换行";
    input.value = "";
    updateCount();
    messageList.replaceChildren();
    renderSessions();
}

async function openSession(session) {
    showStatus();
    // 只处理最近一次打开会话的响应，避免重复追加历史。
    const request = ++historyRequest;
    selectSession(session);
    loadingHistory = true;
    try {
        const history = await requestJson('/api/session/' + encodeURIComponent(session.id) + '/history');
        if (request !== historyRequest || currentSession?.id !== session.id) return;
        for (const message of history) appendMessage(message.role, message.content, message.timestamp);
        scrollToBottom();
    } finally {
        if (request === historyRequest) loadingHistory = false;
    }
}

async function removeSession(session) {
    if (!window.confirm("删除这段对话？")) return;
    await requestJson(`/api/session/${encodeURIComponent(session.id)}`, "DELETE");
    if (currentSession?.id === session.id) selectSession(null);
    await loadSessions();
}

async function loadModels() {
    const models = await requestJson("/api/models");
    modelList.replaceChildren();
    for (const model of models) modelList.add(new Option(modelName(model.name), model.name));
    if (!models.length) showStatus("没有可用模型，请检查服务器配置", true);
    updateCount();
}

function renderCode(language, source) {
    const block = make("div", undefined, "code-block");
    const header = make("header");
    const copy = make("button", "复制");
    copy.type = "button";
    copy.addEventListener("click", async () => {
        try {
            await navigator.clipboard.writeText(source);
            copy.textContent = "已复制";
        } catch {
            copy.textContent = "复制失败";
        }
    });
    header.append(make("span", language || "代码"), copy);
    const code = make("code");
    const tokens = /\/\/[^\n]*|#[^\n]*|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|\b(?:auto|bool|class|const|def|else|for|function|if|import|int|let|namespace|null|return|struct|true|false|using|void|while)\b/g;
    let offset = 0;
    for (const match of source.matchAll(tokens)) {
        code.append(source.slice(offset, match.index));
        const token = match[0];
        const style = token.startsWith("//") || token.startsWith("#") ? "code-comment"
            : token.startsWith('"') || token.startsWith("'") ? "code-string" : "code-keyword";
        code.append(make("span", token, style));
        offset = match.index + token.length;
    }
    code.append(source.slice(offset));
    const pre = make("pre");
    pre.append(code);
    block.append(header, pre);
    return block;
}

function appendInline(parent, text) {
    let offset = 0;
    for (const match of text.matchAll(/`[^`\n]+`|\*\*[^*\n]+\*\*/g)) {
        parent.append(text.slice(offset, match.index));
        const token = match[0];
        parent.append(token.startsWith("`") ? make("code", token.slice(1, -1))
            : make("strong", token.slice(2, -2)));
        offset = match.index + token.length;
    }
    parent.append(text.slice(offset));
}

function renderMarkdown(bubble, content) {
    bubble.classList.remove("plain");
    bubble.replaceChildren();
    const parts = content.split(/^```([\w+-]*)[ \t]*\r?\n([\s\S]*?)^```[ \t]*\r?$/gm);
    for (let index = 0; index < parts.length; index++) {
        const text = parts[index] || "";
        if (index % 3 === 1) {
            bubble.append(renderCode(text, parts[++index].replace(/\r?\n$/, "")));
            continue;
        }
        for (const paragraph of text.trim().split(/\r?\n\s*\r?\n/)) {
            if (!paragraph) continue;
            const heading = paragraph.match(/^(#{1,6})\s+([^\n]+)$/);
            const lines = paragraph.split(/\r?\n/);
            if (heading) {
                const title = make(`h${Math.min(heading[1].length + 1, 6)}`);
                appendInline(title, heading[2]);
                bubble.append(title);
            } else if (lines.every((line) => /^\s*(?:[-*]|\d+\.)\s+/.test(line))) {
                const list = make(/^\s*\d/.test(lines[0]) ? "ol" : "ul");
                for (const line of lines) {
                    const item = make("li");
                    appendInline(item, line.replace(/^\s*(?:[-*]|\d+\.)\s+/, ""));
                    list.append(item);
                }
                bubble.append(list);
            } else {
                const item = make("p");
                appendInline(item, paragraph);
                bubble.append(item);
            }
        }
    }
}

function appendMessage(role, content, timestamp) {
    const message = make("article", undefined, role === "user" ? "message user" : "message");
    const bubble = make("div", undefined, "bubble");
    if (role === "assistant") renderMarkdown(bubble, content);
    else {
        bubble.classList.add("plain");
        bubble.textContent = content;
    }
    const date = new Date(timestamp * 1000);
    const time = make("time", dateFormat.format(date));
    time.dateTime = date.toISOString();
    time.title = dateFormat.format(date);
    time.textContent = date.toLocaleTimeString("zh-CN", { hour: "2-digit", minute: "2-digit" });
    if (role === "assistant") {
        const byline = make("div", undefined, "byline");
        byline.append(icon("bear"), make("strong", modelName(currentSession.model)), time);
        message.append(byline, bubble);
    } else message.append(bubble, time);
    messageList.append(message);
    return bubble;
}

function scrollToBottom() {
    messageList.scrollTop = messageList.scrollHeight;
}

async function readStream(body, onChunk) {
    const reader = body.getReader();
    const decoder = new TextDecoder();
    let pending = "";
    try {
        while (true) {
            const { value, done } = await reader.read();
            pending += decoder.decode(value, { stream: !done });
            const events = pending.split(/\r?\n\r?\n/);
            pending = events.pop();
            if (done && pending) events.push(pending);
            for (const event of events) {
                const lines = event.split(/\r?\n/);
                const data = lines.filter((line) => line.startsWith("data:"))
                    .map((line) => line.slice(5).replace(/^ /, "")).join("\n");
                if (data === "[DONE]") return;
                if (lines.includes("event: error")) throw new Error(data);
                if (data) onChunk(data.startsWith('"') ? JSON.parse(data) : data);
            }
            if (done) throw new Error("回复中断，未收到结束标记");
        }
    } finally {
        reader.releaseLock();
    }
}

async function sendMessage(event) {
    event.preventDefault();
    const message = input.value.trim();
    if (sending || !message || (!currentSession && !modelList.value)) return;
    if (loadingHistory) return showStatus("正在加载历史消息，请稍后发送");

    ++historyRequest;
    sending = true;
    byId("send").disabled = true;
    byId("new-chat").disabled = true;
    renderSessions();
    showStatus("正在回复…");

    // 第一条消息发送时才创建会话，避免留下空白对话。
    if (!currentSession) {
        modelList.disabled = true;
        try {
            const result = await requestJson("/api/session", "POST", { model: modelList.value });
            selectSession({ id: result.session_id, model: result.model, first_user_message: message });
        } catch (error) {
            sending = false;
            byId("new-chat").disabled = false;
            renderSessions();
            updateCount();
            reportError(error);
            return;
        } finally {
            modelList.disabled = false;
        }
    }
    const stamp = Math.floor(Date.now() / 1000);
    appendMessage("user", message, stamp);
    const bubble = appendMessage("assistant", "", stamp);
    bubble.classList.add("plain");
    input.value = "";
    updateCount();
    scrollToBottom();
    let reply = "";

    try {
        const response = await fetch("/api/message/async", {
            method: "POST",
            headers: { "Content-Type": "application/json" },
            body: JSON.stringify({ session_id: currentSession.id, message })
        });
        if (!response.ok) {
            const error = await response.json();
            throw new Error(error.message || "发送失败");
        }
        await readStream(response.body, (chunk) => {
            reply += chunk;
            bubble.textContent = reply;
            scrollToBottom();
        });
        await loadSessions();
        showStatus();
    } catch (error) {
        reportError(error);
    } finally {
        renderMarkdown(bubble, reply);
        sending = false;
        updateCount();
        byId("new-chat").disabled = false;
        renderSessions();
        scrollToBottom();
        input.focus();
    }
}

function updateCount() {
    input.style.height = "auto";
    input.style.height = input.scrollHeight + "px";
    byId("send").disabled = sending || !input.value.trim() || (!currentSession && !modelList.value);
    byId("message-count").textContent = `${input.value.length} / ${input.maxLength}`;
}

byId("new-chat").addEventListener("click", () => {
    showStatus();
    byId("filter").value = "";
    selectSession(null);
    input.focus();
});
byId("sidebar").onclick = () => document.body.classList.toggle(compact.matches ? "drawer" : "collapsed");
byId("shade").onclick = () => document.body.classList.remove("drawer");
byId("filter").oninput = renderSessions;
document.addEventListener("keydown", event => {
    if (event.key === "Escape") document.body.classList.remove("drawer");
});
for (const button of document.querySelectorAll("[data-prompt]")) {
    button.onclick = () => {
        input.setRangeText(button.dataset.prompt + "\n", input.selectionStart, input.selectionEnd, "end");
        updateCount();
        input.focus();
    };
}
function setTheme(dark) {
    document.documentElement.classList.toggle("dark", dark);
    byId("theme").querySelector("span").textContent = dark ? "浅色模式" : "深色模式";
}
setTheme(localStorage.getItem("theme") === "dark");
byId("theme").onclick = () => {
    const dark = !document.documentElement.classList.contains("dark");
    setTheme(dark);
    localStorage.setItem("theme", dark ? "dark" : "light");
};
loadModels().catch(reportError);
form.addEventListener("submit", sendMessage);
input.addEventListener("input", updateCount);
input.addEventListener("keydown", (event) => {
    if (event.key === "Enter" && !event.shiftKey && !event.isComposing) {
        event.preventDefault();
        form.requestSubmit();
    }
});
loadSessions().catch(reportError);
