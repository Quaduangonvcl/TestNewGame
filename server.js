const http = require("http");
const fs = require("fs");
const path = require("path");
const net = require("net");

const PUBLIC = path.join(__dirname, "Client", "public");
const GAME_PORT = 1234;

const server = http.createServer((req, res) =>
{
    let filePath = path.join(PUBLIC, req.url === "/" ? "index.html" : req.url);
    let ext = path.extname(filePath).toLowerCase();
    let mime =
    {
        ".html": "text/html",
        ".js": "application/javascript",
        ".wasm": "application/wasm",
        ".png": "image/png",
        ".css": "text/css",
    }[ext] || "application/octet-stream";

    fs.readFile(filePath, (err, data) =>
    {
        if (err) { res.writeHead(404); res.end("404"); return; }
        res.writeHead(200, { "Content-Type": mime });
        res.end(data);
    });
});

server.on("upgrade", (req, socket, head) =>
{
    const game = net.connect(GAME_PORT, "127.0.0.1", () =>
    {
        const raw = req.method + " " + req.url + " HTTP/1.1\r\n" +
            Object.entries(req.headers).map(([k, v]) => k + ": " + v).join("\r\n") +
            "\r\n\r\n";
        game.write(raw);
        if (head.length) game.write(head);

        game.on("data", d => { try { socket.write(d); } catch(e) {} });
        socket.on("data", d => { try { game.write(d); } catch(e) {} });
        game.on("close", () => { try { socket.destroy(); } catch(e) {} });
        socket.on("close", () => { try { game.destroy(); } catch(e) {} });
    });
    game.on("error", () => { try { socket.destroy(); } catch(e) {} });
    socket.on("error", () => { try { game.destroy(); } catch(e) {} });
});

server.listen(8080, "0.0.0.0", () => console.log("Server: http://localhost:8080"));
