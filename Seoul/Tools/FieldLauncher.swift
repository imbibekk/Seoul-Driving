// Offline map launcher. The web view can request one of a fixed set of game
// actions with numeric arguments. It receives no credentials or file paths.
import AppKit
import WebKit

struct Launch: Equatable {
    let file: String
    let args: [String]

    static func parse(_ message: Any) -> Launch? {
        guard let fields = message as? [String], let action = fields.first else { return nil }
        let args = Array(fields.dropFirst())
        guard args.count <= 4, args.allSatisfy({
            (1...12).contains($0.utf8.count) && $0.utf8.allSatisfy({ $0 >= 48 && $0 <= 57 })
        }) else { return nil }
        let values = args.compactMap(Int.init)
        guard values.count == args.count else { return nil }
        switch action {
        case "play", "live":
            guard (2...3).contains(args.count), (1...99999).contains(values[0]),
                  (0..<8760).contains(values[1]), args.count < 3 || values[2] > 0 else { return nil }
            if action == "live" {
                var options = ["--crossing", args[0], "--hour", args[1]]
                if args.count == 3 { options += ["--link", args[2]] }
                return Launch(file: "Live.command", args: options)
            }
        case "stop":
            guard args.count == 2, (1...999999999).contains(values[0]), (1...9999).contains(values[1]) else { return nil }
        case "metro":
            guard args.isEmpty || (args.count == 4 && values[0] < 341 && values[1] < 341 &&
                values[0] != values[1] && values[2] < 8760 && values[3] < 60) else { return nil }
        case "areas":
            guard args.count == 1, (1...999).contains(values[0]) else { return nil }
        case "walk", "stroll":
            guard args.count == 1, (1...25).contains(values[0]), args[0] == String(values[0]) else { return nil }
        case "districts", "ferry", "junctions", "sajik", "yonsei", "return", "sajik-gate":
            guard args.isEmpty else { return nil }
        case "rider", "commute":
            guard args.isEmpty else { return nil }
            return Launch(file: "Seoul/" + (action == "rider" ? "Rider" : "Commute") + ".command", args: [])
        default: return nil
        }
        return Launch(file: "Seoul/Field.command", args: [action] + args)
    }
}

@MainActor
final class Routes: NSObject, NSApplicationDelegate, WKNavigationDelegate, WKScriptMessageHandler {
    private var window: NSWindow!
    private var web: WKWebView!
    private var task: Process?
    private let home = Bundle.main.bundleURL.deletingLastPathComponent()
    private let resources = Bundle.main.resourceURL!.appendingPathComponent("Guide", isDirectory: true)
    private var pages: [String] {
        let base = ["index.html","Buses.html","Transport.html","Footways.html","Locations.html"]
        return FileManager.default.fileExists(atPath: resources.appendingPathComponent("Connections.html").path)
            ? base + ["Connections.html"] : base
    }
    private let review = CommandLine.arguments.contains("--check")
    private var checked: [Launch] = []
    private var visited: Set<String> = []

    func applicationDidFinishLaunching(_ notification: Notification) {
        NSApp.setActivationPolicy(review ? .accessory : .regular)
        let bar = NSMenu()
        let menu = NSMenu(title: "Seoul Routes")
        bar.addItem(withTitle: "Seoul Routes", action: nil, keyEquivalent: "").submenu = menu
        menu.addItem(withTitle: "Hide Seoul Routes", action: #selector(NSApplication.hide(_:)), keyEquivalent: "h")
        menu.addItem(withTitle: "Close Window", action: #selector(NSWindow.performClose(_:)), keyEquivalent: "w")
        menu.addItem(.separator())
        menu.addItem(withTitle: "Quit Seoul Routes", action: #selector(NSApplication.terminate(_:)), keyEquivalent: "q")
        let edit = NSMenu(title: "Edit")
        bar.addItem(withTitle: "Edit", action: nil, keyEquivalent: "").submenu = edit
        for (label, key) in [("Cut","x"), ("Copy","c"), ("Paste","v"), ("Select All","a")] {
            edit.addItem(withTitle: label, action: NSSelectorFromString(label == "Select All" ? "selectAll:" : label.lowercased()+":"), keyEquivalent: key)
        }
        NSApp.mainMenu = bar
        let config = WKWebViewConfiguration()
        config.websiteDataStore = .nonPersistent()
        config.userContentController.add(self, name: "seoul")
        web = WKWebView(frame: .zero, configuration: config)
        web.navigationDelegate = self
        web.allowsBackForwardNavigationGestures = true
        web.appearance = NSAppearance(named: .darkAqua)
        web.underPageBackgroundColor = NSColor(calibratedRed: 0.047, green: 0.083, blue: 0.106, alpha: 1)
        let screen = NSScreen.main?.visibleFrame.size ?? NSSize(width: 1320, height: 860)
        let rect = NSRect(x: 0, y: 0, width: min(1380, screen.width - 46), height: min(930, screen.height - 76))
        window = NSWindow(contentRect: rect, styleMask: [.titled,.resizable,.closable,.miniaturizable], backing: .buffered, defer: false)
        window.title = "Seoul Routes"
        window.contentMinSize = NSSize(width: 700, height: 490)
        window.contentView = web
        window.isReleasedWhenClosed = false
        window.center()
        if !review {
            window.makeKeyAndOrderFront(nil)
            NSApp.activate(ignoringOtherApps: true)
        } else {
            for bad in [["live","151","1;2"],["play","-1","0"],["areas","/tmp"],["stop","0","1"],
                        ["metro","3","3","50","00"],["play","1813","8760"],["ferry","1"],["exec","4"],
                        ["walk","0"],["walk","26"],["walk","01"],["sajik","1"],["stroll","26"],["stroll","../"],
                        ["yonsei","5"],["return","2"],["sajik-gate","0"]] {
                if Launch.parse(bad) != nil { fail("Rejected input test failed") }
            }
            DispatchQueue.main.asyncAfter(deadline: .now() + 90) { self.fail("Guide review timed out") }
        }
        if !review && CommandLine.arguments.contains("--connections") && pages.contains("Connections.html") {
            open("Connections.html")
        } else {
            open(!review && CommandLine.arguments.contains("--sidewalks") ? "Footways.html" : "index.html")
        }
    }

    private func open(_ name: String) {
        web.loadFileURL(resources.appendingPathComponent(name), allowingReadAccessTo: resources)
    }

    private func page(_ url: URL?) -> Bool {
        guard let url, url.isFileURL, pages.contains(url.lastPathComponent) else { return false }
        return url.deletingLastPathComponent().standardizedFileURL.path == resources.standardizedFileURL.path
    }

    func webView(_ webView: WKWebView, decidePolicyFor action: WKNavigationAction,
                 decisionHandler: @escaping (WKNavigationActionPolicy) -> Void) {
        guard let url = action.request.url else { decisionHandler(.cancel); return }
        if page(url), action.targetFrame?.isMainFrame == true {
            decisionHandler(.allow)
            return
        }
        decisionHandler(.cancel)
        if review || action.navigationType != .linkActivated { return }
        if url.isFileURL {
            let file = url.lastPathComponent
            let local: URL
            if ["Field.md","CREDITS.md","Footways.md","Connections.md"].contains(file) {
                local = home.appendingPathComponent("Seoul").appendingPathComponent(file)
            } else if ["png","csv","geojson"].contains(url.pathExtension.lowercased()) {
                local = home.appendingPathComponent("Field").appendingPathComponent(file)
            } else { return }
            if local.pathExtension == "png" { NSWorkspace.shared.open(local) }
            else { NSWorkspace.shared.activateFileViewerSelecting([local]) }
        } else if url.scheme == "https", let host = url.host,
                  ["data.seoul.go.kr","t-data.seoul.go.kr","scpm.seoul.go.kr","topis.seoul.go.kr","www.openstreetmap.org","www.its.go.kr","www.data.go.kr"].contains(host) {
            NSWorkspace.shared.open(url)
        }
    }

    func userContentController(_ userContentController: WKUserContentController, didReceive message: WKScriptMessage) {
        guard message.name == "seoul", message.webView === web, message.frameInfo.isMainFrame,
              page(message.frameInfo.request.url), let launch = Launch.parse(message.body) else { return }
        if review { checked.append(launch); return }
        guard task == nil else { return }
        let script = home.appendingPathComponent(launch.file)
        guard FileManager.default.isExecutableFile(atPath: script.path),
              FileManager.default.isExecutableFile(atPath: home.appendingPathComponent("Seoul.app/Contents/MacOS/Seoul").path) else {
            fail("Keep Seoul Routes, Seoul.app and the Seoul folder together in the release folder.")
            return
        }
        let game = Process()
        game.executableURL = URL(fileURLWithPath:"/bin/bash")
        game.currentDirectoryURL = home
        game.arguments = [script.path] + launch.args
        let permitted = ["HOME","PATH","USER","LOGNAME","LANG","TMPDIR","SEOUL_ENV_FILE"]
        game.environment = ProcessInfo.processInfo.environment.filter { permitted.contains($0.key) }
        game.standardInput = FileHandle.nullDevice
        game.standardOutput = FileHandle.nullDevice
        game.standardError = FileHandle.nullDevice
        game.terminationHandler = { [weak self] done in
            let status = done.terminationStatus
            DispatchQueue.main.async {
                guard let self else { return }
                self.task = nil
                self.window.makeKeyAndOrderFront(nil)
                NSApp.activate(ignoringOtherApps: true)
                if status != 0 { self.fail("The game closed with code \(status). Check that the release files are together, or try Play.command in Finder.") }
            }
        }
        do {
            try game.run()
            task = game
            window.orderOut(nil)
        } catch { fail("Unable to run the local game launcher.") }
    }

    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool { true }
    func applicationShouldHandleReopen(_ sender: NSApplication, hasVisibleWindows: Bool) -> Bool {
        if task == nil { window.makeKeyAndOrderFront(nil) }
        return true
    }
    func webView(_ webView: WKWebView, didFail navigation: WKNavigation!, withError error: Error) { fail("Could not open the local map.") }
    func webView(_ webView: WKWebView, didFailProvisionalNavigation navigation: WKNavigation!, withError error: Error) { fail("Could not read the local guide.") }
    private func fail(_ reason: String) {
        if review { print(reason); exit(1) }
        let alert = NSAlert()
        alert.messageText = "Seoul Routes"
        alert.informativeText = reason
        alert.runModal()
    }

    // Exercise the same signed pages and bridge without launching the game or any network services.
    func webView(_ webView: WKWebView, didFinish navigation: WKNavigation!) {
        guard review, let name = webView.url?.lastPathComponent, visited.insert(name).inserted else { return }
        let script: String
        switch name {
        case "index.html":
            script = "ui.driveNow.click(); ui.liveNow.click(); ui.driveSite.click(); tourVisit(12); ui.liveTour.click(); 'ready'"
        case "Buses.html":
            script = "ui.startStop.click(); ui.q.value='240 07281'; results(); choose(1); ui.startStop.click(); 'ready'"
        case "Transport.html":
            script = "ui.startRail.click(); ui.startArea.click(); ui.ferry.click(); 'ready'"
        case "Footways.html":
            script = "document.getElementById('launch').click(); selectSite(7); show('plan'); document.getElementById('launch').click(); if(spot.pair){show('people'); document.getElementById('launch').click();} 'ready'"
        case "Locations.html":
            script = "document.getElementById('launch').click(); 'ready'"
        case "Connections.html":
            script = """
            Array.from(document.querySelectorAll('[data-trip]')).forEach((el, i) => {
              el.click();
              if (document.getElementById('current').textContent !== ['4.36 km','4.23 km','4.02 km'][i])
                throw new Error('Unexpected drive distance');
              document.querySelectorAll('.steps button')[4].click();
              if (document.getElementById('street').textContent !== (i===1 ? '현저고가도로' : '금화터널'))
                throw new Error('Wrong route preview');
              document.getElementById('launch').click();
            }); 'ready'
            """
        default: fail("Invalid guide page"); return
        }
        webView.evaluateJavaScript(script) { value, error in
            guard error == nil, value as? String == "ready" else {
                self.fail("Guide interaction failed in " + name + " " + String(describing:error)); return
            }
            DispatchQueue.main.asyncAfter(deadline:.now()+0.2) {
                if self.visited.count < self.pages.count {
                    self.open(self.pages[self.visited.count])
                    return
                }
                let all = self.checked.map(\.args)
                let drives = self.pages.contains("Connections.html") ? [["yonsei"],["return"],["sajik-gate"]] : []
                guard Array(all.suffix(drives.count)) == drives else {
                    self.fail("Unexpected Yonsei drive selections"); return
                }
                let values = Array(all.dropLast(drives.count))
                let hasWalk = FileManager.default.fileExists(atPath: self.resources.appendingPathComponent("Walk_Pass_01.png").path)
                guard values.count == (hasWalk ? 13 : 12),
                      values[0] == ["play","1813","3056","1000012100"],
                      values[1] == ["--crossing","151","--hour","3056"],
                      values[2] == values[0],
                      values[3].prefix(4) == ["--crossing","917","--hour","3056"],
                      values[4] == ["stop","100100049","57"], values[5].last == "119",
                      values[6] == ["metro","144","317","3056","15"],
                      values[7] == ["areas","88"], values[8] == ["ferry"],
                      values[9] == ["sajik"], values[10] == ["walk","7"],
                      !hasWalk || values[11] == ["stroll","7"],
                      values.last?.count == 3, values.last?.first == "play", values.last?.last == "3056" else {
                    self.fail("Unexpected game selections " + String(describing:values)); return
                }
                print("Seoul Routes passed all \(all.count) map actions and 17 rejected inputs. No game or feed started.")
                exit(0)
            }
        }
    }
}

@main struct Main {
    @MainActor static func main() {
        let routes = Routes()
        let application = NSApplication.shared
        application.delegate = routes
        withExtendedLifetime(routes) { application.run() }
    }
}
