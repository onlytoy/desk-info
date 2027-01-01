"""Run a local clock installer, optionally within the adjacent Xiaozhi console."""
import argparse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import secrets
import sys
import threading
import webbrowser

# Embedded Python isolates sys.path and omits the script directory.
sys.path.insert(0, str(Path(__file__).resolve().parent))
from installer import HERE, detect, perform
from compatibility import inspect_usb


def create(panel=None):
    token = secrets.token_urlsafe(32)
    busy = threading.Lock()
    base = BaseHTTPRequestHandler
    if panel:
        sys.path.insert(0, str(panel))
        import server as upstream
        base = upstream.ControlPanelHandler

    class Handler(base):
        def local_request(self):
            host = "127.0.0.1:{}".format(self.server.server_port)
            origin = self.headers.get("Origin")
            if self.headers.get("Host") == host and origin in (None, "http://" + host):
                return True
            self.send_error(403)
            return False

        def reply(self, code, content, mime):
            self.send_response(code)
            self.send_header("Content-Type", mime)
            self.send_header("Cache-Control", "no-store")
            self.send_header("X-Frame-Options", "DENY")
            self.send_header("Content-Length", str(len(content)))
            self.end_headers()
            self.wfile.write(content)

        def do_GET(self):
            if not self.local_request():
                return
            path = self.path.partition("?")[0]
            if path == "/desk-clock/preview.png":
                preview = HERE / "preview.png"
                if not preview.is_file():
                    preview = HERE.parent / "docs/images/nas-apps.png"
                return self.reply(200, preview.read_bytes(), "image/png")
            if path == "/desk-clock" or (not panel and path == "/"):
                page = (HERE / "index.html").read_text(encoding="utf-8")
                back = '<p><a href="/">返回小智控制台</a></p>' if panel else ""
                page = page.replace("<!--PANEL_LINK-->", back).replace("__TOKEN__", token)
            elif panel and path in ("/", "/index.html"):
                page = (panel / "static/index.html").read_text(encoding="utf-8")
                anchor = '<div class="nav-actions">'
                link = '<a class="btn btn-ghost btn-sm" href="/desk-clock">时钟桌面</a>'
                if anchor in page:
                    page = page.replace(anchor, anchor + link, 1)
                else:
                    page = page.replace("<body>", "<body>" + link, 1)
            elif panel:
                return super().do_GET()
            else:
                return self.send_error(404)
            self.reply(200, page.encode(), "text/html; charset=utf-8")

        def do_POST(self):
            if not self.local_request():
                return
            if self.path != "/desk-clock/action":
                if panel:
                    return super().do_POST()
                return self.send_error(404)
            if self.headers.get("X-Clock-Token") != token:
                return self.send_error(403)
            try:
                size = int(self.headers.get("Content-Length", "0"))
                if not 0 < size <= 2048:
                    raise ValueError("请求大小无效")
                data = json.loads(self.rfile.read(size))
                if not busy.acquire(blocking=False):
                    raise ValueError("正在操作设备，请稍后再试。")
                try:
                    if data["action"] == "inspect":
                        result = inspect_usb(data.get("version", ""))
                    elif data["action"] == "detect":
                        _, serial = detect()
                        result = dict(serial=serial, message="USB 已连接。核对上方序列号后即可安装或检查状态。")
                    else:
                        result = dict(message=perform(data["action"], data["serial"]))
                finally:
                    busy.release()
                code = 200
            except Exception as exc:
                result = dict(message=str(exc))
                code = 400
            self.reply(code, json.dumps(result).encode(), "application/json")

    if panel:
        http = upstream.create_server("127.0.0.1", 0, device_host=None)
        http.RequestHandlerClass = Handler
        return http
    return ThreadingHTTPServer(("127.0.0.1", 0), Handler)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--panel", type=Path, help="小智控制台的 panel 目录")
    parser.add_argument("--no-browser", action="store_true")
    args = parser.parse_args()
    panel = args.panel or (HERE.parent / "panel" if not (HERE / "python").exists() else None)
    if args.panel and not (panel / "server.py").is_file():
        parser.error("找不到指定目录的 server.py")
    panel = panel.resolve() if panel and (panel / "server.py").is_file() else None
    http = create(panel)
    url = "http://127.0.0.1:{}/".format(http.server_port)
    print("在浏览器打开 " + url + "   按 Ctrl+C 关闭", flush=True)
    if not args.no_browser:
        webbrowser.open(url)
    try:
        http.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        http.server_close()
