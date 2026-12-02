"""PicoNano 本地监控窗口与 Windows 托盘。 / Local session monitor and Windows notification area."""
import ctypes
import json
import os
import queue
import sqlite3
import sys
import threading
import time
import tkinter as tk
from ctypes import wintypes
from pathlib import Path
from tkinter import messagebox, ttk

import pystray
import serial
from PIL import Image, ImageDraw, ImageTk
from serial.tools import list_ports

import agent_workbench as wb
from agent_workbench_runtime import RuntimeStatus

NAMES = {"codex": "Codex", "antigravity": "Antigravity", "grok": "Grok Build", "deepseek": "DeepSeek Harness"}
LABELS = ("待机", "分析中", "正在编辑", "正在测试", "等待确认", "本轮结束", "遇到错误", "工作中", "读取文件", "状态待更新")
PAPER, WHITE, INK, MUTED, LINE = "#f5f5ef", "#ffffff", "#20312b", "#53675e", "#d5ddd5"
GREEN, PALE, AMBER = "#226854", "#e4eee5", "#925812"
FONT = "Microsoft YaHei UI"
AUTO = "自动检测"
APP_NAME = "PicoNano · AI看板"


def icon_image(size):
    image = Image.new("RGBA", (32, 32), (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    draw.rounded_rectangle((0, 0, 31, 31), 7, fill=INK)
    draw.rectangle((5, 7, 26, 22), fill="#f5f5df")
    draw.rectangle((8, 10, 23, 18), fill=GREEN)
    for x in (11, 18):
        draw.rectangle((x, 12, x+1, 15), fill=WHITE)
    draw.rectangle((14, 22, 17, 24), fill="#f5f5df")
    draw.rectangle((10, 25, 21, 26), fill="#f5f5df")
    return image.resize((size, size), Image.Resampling.NEAREST)


class Instance:
    """用本用户的数据库路径分隔实例，再次启动唤回窗口。 / A second launch signals the existing window."""
    def __init__(self):
        import hashlib
        self.kernel = ctypes.WinDLL("kernel32", use_last_error=True)
        self.kernel.CreateEventW.argtypes = [wintypes.LPVOID, wintypes.BOOL, wintypes.BOOL, wintypes.LPCWSTR]
        self.kernel.CreateEventW.restype = wintypes.HANDLE
        for fn in ("SetEvent", "CloseHandle"):
            getattr(self.kernel, fn).argtypes = [wintypes.HANDLE]
        self.kernel.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]
        tag = hashlib.sha256(str(wb.ROOT.resolve()).casefold().encode()).hexdigest()[:16]
        self.event = self.kernel.CreateEventW(None, False, False, "Local\\PicoNanoDashboard-" + tag)
        if not self.event:
            raise ctypes.WinError(ctypes.get_last_error())
        self.existing = ctypes.get_last_error() == 183
        if self.existing:
            self.kernel.SetEvent(self.event)

    def requested(self):
        return self.kernel.WaitForSingleObject(self.event, 0) == 0

    def close(self):
        self.kernel.CloseHandle(self.event)


def ports_available():
    devices = list(list_ports.comports())
    targets = {p.device: p.serial_number for p in devices if (p.vid, p.pid) == (0x303A, 0x1001)}
    return sorted(p.device for p in devices), targets


class Monitor(threading.Thread):
    """后台线程独占串口，Tk 主线程只处理显示。 / The worker owns serial I/O; only the main thread touches Tk."""
    def __init__(self, settings, messages):
        super().__init__(daemon=True, name="PicoNano USB")
        self.settings = settings
        self.messages = messages
        self.commands = queue.Queue()
        self.stop_event = threading.Event()
        self.readers = RuntimeStatus()

    def run(self):
        port = None
        try:
            while not self.stop_event.is_set():
                try:
                    devices, targets = ports_available()
                    while not self.commands.empty():
                        op, value = self.commands.get_nowait()
                        if op == "source":
                            wb.set_enabled(*value)
                        else:
                            self.settings[op] = value
                            if op == "port" and value in targets:
                                self.settings["device_serial"] = targets[value]
                            wb.write_file(wb.ROOT/"gui.json", json.dumps(self.settings).encode())
                    enabled = wb.enabled_clients()
                    self.readers.update(enabled)
                    rows = wb.visible_sessions()
                    preferred = self.settings.get("port", AUTO)
                    paired = self.settings.get("device_serial")
                    match = [name for name, identity in targets.items() if identity and identity == paired]
                    target = (match[0] if len(match) == 1 else None) if preferred == AUTO else preferred
                    if not self.settings.get("usb", True):
                        target, status = None, "USB 已暂停"
                    elif preferred == AUTO and not paired and targets:
                        status = "请选择设备端口"
                    else:
                        status = "等待 USB 设备"
                    if port and port.port != target:
                        port.close()
                        port = None
                    if target:
                        try:
                            if port is None:
                                port = wb.open_port(target)
                            wb.write_snapshot(port, wb.snapshot(rows))
                            status = "USB 已连接 · " + target
                        except (serial.SerialException, OSError) as error:
                            if port:
                                port.close()
                            port = None
                            status = target + (" · 端口占用" if "Permission" in str(error) or "denied" in str(error).lower() else " · 等待重连")
                    self.messages.put(("state", (enabled, rows, devices, self.settings.copy(), status)))
                except (OSError, ValueError, sqlite3.Error) as error:
                    self.messages.put(("error", str(error)))
                self.stop_event.wait(1.5)
        finally:
            if port:
                port.close()


def text(parent, value, size=10, color=INK, bg=WHITE, bold=False, **kwargs):
    return tk.Label(parent, text=value, fg=color, bg=bg, font=(FONT, size, "bold" if bold else "normal"),
                    anchor="w", **kwargs)


def button(parent, value, command):
    return ttk.Button(parent, text=value, command=command, cursor="hand2", takefocus=True)


class Dashboard:
    def __init__(self, root, instance):
        self.root, self.instance = root, instance
        self.messages = queue.Queue()
        self.tray_ready = False
        self.minimized = False
        self.closed = False
        self.rendered = None
        root.title(APP_NAME)
        root.geometry("860x505")
        root.minsize(745, 464)
        root.configure(bg=PAPER)
        self.logo = ImageTk.PhotoImage(icon_image(40))
        root.iconphoto(True, self.logo)
        self.style = ttk.Style()
        self.style.configure("TButton", padding=(9, 5), font=(FONT, 9))
        root.option_add("*TCombobox*Listbox.font", (FONT, 10))
        with wb.database():
            pass
        settings = {"port": AUTO, "usb": True}
        try:
            saved = json.loads((wb.ROOT/"gui.json").read_text(encoding="utf8"))
            if isinstance(saved, dict):
                if isinstance(saved.get("port"), str):
                    settings["port"] = saved["port"]
                if isinstance(saved.get("usb"), bool):
                    settings["usb"] = saved["usb"]
                if isinstance(saved.get("device_serial"), str):
                    settings["device_serial"] = saved["device_serial"]
        except (OSError, ValueError):
            pass
        self.worker = Monitor(settings.copy(), self.messages)
        self._build(settings)
        root.protocol("WM_DELETE_WINDOW", self.hide)
        root.bind("<Unmap>", self.on_minimize, add="+")
        menu = pystray.Menu(pystray.MenuItem("打开 AI看板", lambda *_: self.messages.put(("show", None)), default=True),
                            pystray.MenuItem("退出", lambda *_: self.messages.put(("exit", None))))
        self.tray = pystray.Icon("piconano-dashboard", icon_image(32), APP_NAME, menu)
        threading.Thread(target=self.tray.run, args=(self.tray_setup,), daemon=True, name="PicoNano tray").start()
        self.worker.start()
        root.after(120, self.poll)

    def tray_setup(self, icon):
        icon.visible = True
        self.messages.put(("tray-ready", None))

    def _build(self, settings):
        root = self.root
        header = tk.Frame(root, bg=PAPER)
        header.pack(fill="x", padx=24, pady=(19, 16))
        tk.Label(header, image=self.logo, bg=PAPER).pack(side="left", padx=(0, 12))
        title = tk.Frame(header, bg=PAPER)
        title.pack(side="left")
        text(title, "PicoNano", 9, GREEN, PAPER, True).pack(anchor="w")
        text(title, "AI看板", 19, INK, PAPER, True).pack(anchor="w")
        self.tray_btn = button(header, "收起到托盘", self.hide)
        self.tray_btn.pack(side="right")
        body = tk.Frame(root, bg=LINE, highlightthickness=1, highlightbackground=LINE)
        body.pack(fill="both", expand=True, padx=24)
        body.columnconfigure(1, weight=1)
        body.rowconfigure(0, weight=1)
        left = tk.Frame(body, bg="#edf1e9", width=194)
        left.grid(row=0, column=0, sticky="nsew", padx=(0, 1))
        left.grid_propagate(False)
        text(left, "监控来源", 11, INK, "#edf1e9", True).pack(anchor="w", padx=15, pady=(16, 11))
        self.choices = {}
        for name, title in NAMES.items():
            var = tk.BooleanVar(value=name in wb.enabled_clients())
            self.choices[name] = var
            tk.Checkbutton(left, text=title, variable=var, anchor="w", bg="#edf1e9", activebackground=PALE,
                           fg=INK, activeforeground=INK, selectcolor=WHITE, padx=10, pady=5, cursor="hand2",
                           font=(FONT, 10), command=lambda n=name,v=var: self.worker.commands.put(("source", (n, v.get())))).pack(fill="x", padx=4)
        button(left, "接入设置…", self.configure_hooks).pack(side="bottom", anchor="w", padx=15, pady=14)
        main = tk.Frame(body, bg=WHITE)
        main.grid(row=0, column=1, sticky="nsew")
        bar = tk.Frame(main, bg=WHITE)
        bar.pack(fill="x", padx=19, pady=(15, 6))
        text(bar, "看板会话", 13, bold=True).pack(side="left")
        self.count = text(bar, "0 个会话", 10, MUTED)
        self.count.pack(side="right")
        listing = tk.Frame(main, bg=WHITE)
        listing.pack(fill="both", expand=True, padx=19, pady=(0, 12))
        canvas = tk.Canvas(listing, bg=WHITE, highlightthickness=0)
        scroll = ttk.Scrollbar(listing, orient="vertical", command=canvas.yview)
        scroll.pack(side="right", fill="y")
        canvas.pack(side="left", fill="both", expand=True)
        canvas.configure(yscrollcommand=scroll.set)
        self.cards = tk.Frame(canvas, bg=WHITE)
        window = canvas.create_window(0, 0, anchor="nw", window=self.cards)
        def fit_cards():
            self.cards.update_idletasks()
            width, height = canvas.winfo_width(), self.cards.winfo_reqheight()
            canvas.itemconfigure(window, height=height)
            canvas.configure(scrollregion=(0, 0, width, height))
        def resize_list(event):
            canvas.itemconfigure(window, width=event.width)
            canvas.configure(scrollregion=(0, 0, event.width, self.cards.winfo_reqheight()))
        canvas.bind("<Configure>", resize_list)
        self.fit_cards = fit_cards
        def wheel(event):
            if event.widget == canvas or str(event.widget).startswith(str(self.cards)):
                canvas.yview_scroll(-int(event.delta / 120), "units")
        root.bind("<MouseWheel>", wheel, add="+")
        footer = tk.Frame(root, bg=PAPER)
        footer.pack(fill="x", padx=24, pady=14)
        self.link = text(footer, "正在检查 USB…", 10, GREEN, PAPER, True)
        self.link.pack(side="left")
        self.pause = button(footer, "暂停 USB", self.toggle_usb)
        self.pause.pack(side="right")
        self.port = tk.StringVar(value=settings["port"])
        self.ports = ttk.Combobox(footer, textvariable=self.port, values=(AUTO,), width=11, state="readonly")
        self.ports.pack(side="right", padx=7)
        self.ports.bind("<<ComboboxSelected>>", lambda _: self.worker.commands.put(("port", self.port.get())))
        self.usb_on = settings["usb"]
        self.render_cards([])

    def configure_hooks(self):
        dialog = tk.Toplevel(self.root)
        dialog.title("接入设置")
        dialog.transient(self.root)
        dialog.configure(bg=WHITE)
        dialog.resizable(False, False)
        pane = tk.Frame(dialog, bg=WHITE)
        pane.pack(padx=22, pady=20)
        text(pane, "客户端事件接入", 14, bold=True).pack(anchor="w")
        text(pane, "DeepSeek 桌面会话自动接入。合并 hook 前会备份原配置。", 10, MUTED).pack(anchor="w", pady=(4, 12))
        paths = {"codex": Path.home()/".codex/hooks.json", "antigravity": Path.home()/".gemini/config/hooks.json",
                 "grok": Path.home()/".grok/hooks/piconano.json"}
        for client, name in NAMES.items():
            row = tk.Frame(pane, bg=WHITE)
            row.pack(fill="x", pady=3)
            text(row, name).pack(side="left")
            def install(n=client):
                try:
                    if n == "deepseek":
                        events = list(RuntimeStatus().deepseek())
                        if events:
                            _, project, state, at = max(events, key=lambda event: event[-1])
                            info = f"{project} · {LABELS[wb.STATES.index(state)]}\n最近事件 {time.strftime('%H:%M:%S', time.localtime(at))}"
                        else:
                            info = "等待 DeepSeek Harness 桌面或 CLI 的新会话事件。"
                    else:
                        path = paths[n]
                        if not messagebox.askyesno("合并接入配置", str(path), parent=dialog):
                            return
                        backup = wb.install_hooks(n, path)
                        info = f"配置已就绪。{chr(10)}{path}"
                        if backup:
                            info += f"{chr(10)}备份：{backup.name}"
                        if n == "codex":
                            info += "\n可在 Codex 设置 → Hooks 中检查待信任项。"
                    messagebox.showinfo("接入设置", info, parent=dialog)
                except (OSError, ValueError, TypeError, RuntimeError) as exc:
                    messagebox.showerror("配置失败", str(exc), parent=dialog)
            button(row, "检查本地会话" if client=="deepseek" else "合并配置", install).pack(side="right")
        button(pane, "关闭", dialog.destroy).pack(anchor="e", pady=(14, 0))

    def render_cards(self, rows):
        if rows == self.rendered:
            return
        self.rendered = list(rows)
        for child in self.cards.winfo_children():
            child.destroy()
        self.count.configure(text=f"{len(rows)} 个会话")
        if not rows:
            text(self.cards, "等待工作事件", 13, MUTED).pack(anchor="center", expand=True)
        for client, sid, stage, project, updated in rows:
            row = tk.Frame(self.cards, bg=WHITE)
            row.pack(fill="x", pady=(1, 0))
            tk.Frame(row, bg=LINE, height=1).pack(fill="x", pady=(0, 4))
            glyph = "!" if stage in (4, 6) else "●" if stage not in (0, 5, 9) else "○"
            color = AMBER if stage==4 else "#aa413d" if stage==6 else GREEN
            text(row, glyph, 13, color, bold=True).pack(side="left", padx=(1, 10))
            name = tk.Frame(row, bg=WHITE)
            name.pack(side="left", fill="x", expand=True)
            text(name, project, 11, bold=True).pack(anchor="w")
            text(name, NAMES[wb.CLIENTS[client]] + "  ·  " + sid[:6], 9, MUTED).pack(anchor="w", pady=(0, 2))
            meta = tk.Frame(row, bg=WHITE)
            meta.pack(side="right")
            text(meta, LABELS[stage], 10, color, bold=True).pack(anchor="e")
            text(meta, time.strftime("%H:%M:%S", time.localtime(updated)), 9, MUTED).pack(anchor="e")
        self.fit_cards()

    def toggle_usb(self):
        self.worker.commands.put(("usb", not self.usb_on))

    def on_minimize(self, event):
        if event.widget is self.root:
            self.root.after(40, self.hide_if_iconic)

    def hide_if_iconic(self):
        if not self.closed and self.root.state() == "iconic":
            self.hide()

    def hide(self):
        if self.tray_ready:
            self.minimized = True
            self.root.withdraw()
        elif self.root.state() != "iconic":
            self.root.iconify()

    def show(self):
        self.minimized = False
        self.root.deiconify()
        self.root.state("normal")
        self.root.lift()
        self.root.focus_force()

    def poll(self):
        if self.instance.requested():
            self.show()
        while not self.messages.empty():
            event, value = self.messages.get_nowait()
            if event == "exit":
                self.close()
                return
            if event == "show":
                self.show()
            elif event == "tray-ready":
                self.tray_ready = True
            elif event == "error":
                self.link.configure(text=value[:52], fg=AMBER)
            elif event == "state":
                enabled, rows, devices, settings, status = value
                for name, choice in self.choices.items():
                    choice.set(name in enabled)
                self.ports.configure(values=list(dict.fromkeys([AUTO, *devices, self.port.get()])))
                self.usb_on = settings.get("usb", True)
                self.pause.configure(text="暂停 USB" if self.usb_on else "连接 USB")
                self.link.configure(text=status, fg=GREEN if "已连接" in status else MUTED)
                self.tray.title = APP_NAME + " · " + status
                self.render_cards(rows)
        self.root.after(160, self.poll)

    def close(self):
        self.closed = True
        self.worker.stop_event.set()
        self.worker.join(timeout=4)
        self.tray.stop()
        self.root.destroy()


def main():
    if os.name != "nt":
        raise SystemExit("PicoNano desktop currently targets Windows")
    if len(sys.argv) == 3 and sys.argv[1] == "--write-icon":
        icon_image(128).save(sys.argv[2], sizes=[(16,16), (24,24), (32,32), (48,48), (128,128)])
        return
    instance = Instance()
    try:
        if instance.existing:
            return
        ctypes.windll.user32.SetProcessDPIAware()
        root = tk.Tk()
        Dashboard(root, instance)
        root.mainloop()
    finally:
        instance.close()


if __name__ == "__main__":
    main()
