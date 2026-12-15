// SPDX-License-Identifier: GPL-3.0-only
// The web page in German and Simplified Chinese; English is what app.js and index.html say, and what shows for anything
// not listed here. It translates the page as it is rendered (a MutationObserver), so app.js needs no change, and keeps each
// text's English to switch languages. Loads before the other scripts, alone or concatenated in front of them.
//
// Names are not ours to translate: device, profile, game and host names and the log stay as they are (see textRule), and a
// name inside one of our sentences is carried over untouched. Text is only ever written as text, never as HTML.
//
// New interface text: add a line to STRINGS (or a pattern), then write tr('...') or just the English.
'use strict';

(() => {
  // English, German, Chinese.
  const STRINGS = [
    // Login, header, banners.
    ['Sign in with the login you set in the app on the console.', 'Melde dich mit den Zugangsdaten an, die du in der App auf der Konsole festgelegt hast.', '请使用你在主机应用中设置的账号登录。'],
    ['User name', 'Benutzername', '用户名'],
    ['Password', 'Passwort', '密码'],
    ['Remember me on this device (30 days)', 'Auf diesem Gerät angemeldet bleiben (30 Tage)', '在此设备上保持登录（30 天）'],
    ['Sign in', 'Anmelden', '登录'],
    ['Sign out', 'Abmelden', '退出登录'],
    ['Also signs out every device that is remembered', 'Meldet auch alle gemerkten Geräte ab', '同时让所有已记住的设备退出登录'],
    ['Sections', 'Bereiche', '页面分区'],
    ['Language', 'Sprache', '语言'],
    ['Auto', 'Automatisch', '自动'],
    ['Overview', 'Übersicht', '概览'],
    ['Players', 'Spieler', '玩家'],
    ['Devices', 'Geräte', '设备'],
    ['Apps', 'Apps', '应用'],
    ['Settings', 'Einstellungen', '设置'],
    ['Logs', 'Protokolle', '日志'],
    ['Restart host', 'Host neu starten', '重启主机端'],
    ['Close this message', 'Meldung schließen', '关闭此消息'],
    ['Close', 'Schließen', '关闭'],
    ['Review in Devices', 'Unter Geräte prüfen', '到“设备”中查看'],
    ['Dismiss', 'Ausblenden', '暂时忽略'],
    ["Don't show again", 'Nicht mehr anzeigen', '不再提示'],
    ["Saved settings aren't applied yet: the host reads them when it starts.", 'Gespeicherte Einstellungen gelten noch nicht: Der Host liest sie beim Start.', '已保存的设置尚未生效：主机端在启动时读取设置。'],
    ['Saved settings are not applied yet: the host reads them when it starts.', 'Gespeicherte Einstellungen gelten noch nicht: Der Host liest sie beim Start.', '已保存的设置尚未生效：主机端在启动时读取设置。'],
    ['Failed to fetch', 'Keine Verbindung zum Host', '无法连接到主机端'],

    // Overview.
    ['Test controller', 'Controller testen', '测试控制器'],
    ['Diagnostic report', 'Diagnosebericht', '诊断报告'],
    ['Controller test', 'Controller-Test', '控制器测试'],
    ['Status', 'Status', '状态'],
    ['Go to pairing', 'Zur Kopplung', '前往配对'],
    ['Copy host address', 'Host-Adresse kopieren', '复制主机地址'],
    ['Device to pair', 'Zu koppelndes Gerät', '要配对的设备'],
    ['Choose a device', 'Gerät auswählen', '选择设备'],
    ['Pairing failed. Request a new PIN in Moonlight and check the selected device.',
      'Kopplung fehlgeschlagen. Fordere in Moonlight eine neue PIN an und prüfe das ausgewählte Gerät.',
      '配对失败。请在 Moonlight 中请求新的配对码，并检查所选设备。'],
    ['Pairing', 'Kopplung', '配对'],
    ['Add the console in Moonlight, then enter the PIN Moonlight shows.', 'Füge die Konsole in Moonlight hinzu und gib dann die PIN ein, die Moonlight anzeigt.', '在 Moonlight 中添加此主机，然后输入 Moonlight 显示的 PIN。'],
    ['PIN', 'PIN', 'PIN'],
    ['Device name (optional)', 'Gerätename (optional)', '设备名称（可选）'],
    ['Device name', 'Gerätename', '设备名称'],
    ['Pair', 'Koppeln', '配对'],
    ['Streams', 'Streams', '串流'],
    ['Reset trigger peaks', 'Trigger-Maxima zurücksetzen', '重置扳机峰值'],
    ['Recent streams', 'Letzte Streams', '最近的串流'],
    ['The host measures what it sends. Check Moonlight for dropped frames. Picture requests can also occur at startup.',
      'Der Host misst den Versand. Verlorene Bilder siehst du in Moonlight. Auch beim Start werden Bilder angefordert.',
      '主机测量发送量。请在 Moonlight 查看丢帧。启动时也可能请求新画面。'],
    ['Stream report', 'Stream-Bericht', '串流报告'],
    ['Repeat with the same client, codec and bitrate. Change one setting at a time. Leave unknown values blank.',
      'Mit demselben Client, Codec und derselben Bitrate wiederholen. Jeweils nur eine Einstellung ändern. Unbekannte Werte leer lassen.',
      '使用相同的客户端、编解码器和码率重试。每次只更改一项设置。未知值请留空。'],
    ['Network path', 'Netzwerkweg', '网络路径'],
    ['Direct Tailnet address', 'Direkte Tailnet-Adresse', '直连 Tailnet 地址'],
    ['Subnet router', 'Subnetzrouter', '子网路由器'],
    ['Other', 'Sonstige', '其他'],
    ['Download report', 'Bericht herunterladen', '下载报告'],
    ['TV state', 'TV-Status', '电视状态'],
    ['TV on', 'TV an', '电视开启'],
    ['TV in standby', 'TV im Standby', '电视待机'],
    ['HDMI unplugged', 'HDMI abgesteckt', 'HDMI 已拔出'],
    ['PS5 output', 'PS5-Ausgabe', 'PS5 输出'],
    ['Frames dropped in Moonlight', 'Verlorene Bilder in Moonlight', 'Moonlight 丢帧数'],
    ['Capture stopped. Check for a game switch or retry with the TV on.',
      'Aufnahme unterbrochen. Spielwechsel prüfen oder mit eingeschaltetem TV wiederholen.', '采集曾中断。请检查是否切换了游戏，或打开电视后重试。'],
    ['No device is waiting for a PIN.', 'Kein Gerät wartet auf eine PIN.', '没有设备在等待 PIN。'],
    ['waiting for PIN', 'wartet auf PIN', '等待 PIN'],
    ['Deny', 'Ablehnen', '拒绝'],
    ['Nothing is streaming.', 'Es läuft kein Stream.', '当前没有串流。'],
    ['Trouble:', 'Problem:', '异常：'],
    ['Note:', 'Hinweis:', '注意：'],
    ['Numbers', 'Zahlen', '查看数据'],
    ['Hide numbers', 'Zahlen ausblenden', '隐藏数据'],
    ['Show this device in Devices', 'Dieses Gerät unter Geräte anzeigen', '在“设备”中查看此设备'],
    ['joined', 'beigetreten', '已加入'],
    ['live', 'live', '进行中'],
    ['End stream', 'Stream beenden', '结束串流'],
    ['Round trip to the device', 'Laufzeit zum Gerät und zurück', '到设备的往返延迟'],
    ['No stream has ended yet.', 'Noch kein Stream beendet.', '还没有已结束的串流。'],
    ['Show fewer', 'Weniger anzeigen', '收起'],
    ['Unknown device', 'Unbekanntes Gerät', '未知设备'],
    ['End time unknown', 'Ende unbekannt', '结束时间未知'],
    ['Ended', 'Beendet', '结束于'],
    ['No picture requests recorded.', 'Keine Bildanforderungen erfasst.', '未记录画面请求。'],
    ['Copy', 'Kopieren', '复制'],
    ['Copy the address to add the console in Moonlight from outside your network', 'Adresse kopieren, um die Konsole von außerhalb deines Netzwerks in Moonlight hinzuzufügen', '复制地址，以便在网络外部的 Moonlight 中添加此主机'],
    ['Copying failed: select the address and copy it by hand', 'Kopieren fehlgeschlagen: Markiere die Adresse und kopiere sie selbst', '复制失败：请选中地址后手动复制'],
    ['Stream', 'Stream', '串流'],
    ['App', 'App', '应用'],
    ['Pending pairings', 'Offene Kopplungen', '待处理配对'],
    ['Version', 'Version', '版本'],
    ['Firmware', 'Firmware', '固件'],
    ['Base port', 'Basisport', '基础端口'],
    ['UPnP', 'UPnP', 'UPnP'],
    ['Internet address', 'Internetadresse', '公网地址'],
    ['Control socket', 'Steuerport', '控制端口'],
    ["open to the LAN (control_lan): anyone in your network can pair devices, change this page's login and stop the host. Delete the file unless you develop on a network you trust.",
      'im LAN offen (control_lan): Jeder in deinem Netzwerk kann Geräte koppeln, die Anmeldung dieser Seite ändern und den Host beenden. Lösche die Datei, außer du entwickelst in einem vertrauenswürdigen Netzwerk.',
      '已向局域网开放（control_lan）：网络中的任何人都可以配对设备、修改本页面的登录信息并停止主机端。除非你在受信任的网络中开发，否则请删除该文件。'],
    ['running', 'läuft', '运行中'],
    ['none', 'keiner', '无'],
    ['off (Settings)', 'aus (Einstellungen)', '已关闭（见“设置”）'],
    ['looking for the router', 'Router wird gesucht', '正在查找路由器'],
    ['no UPnP router answered', 'kein UPnP-Router hat geantwortet', '没有 UPnP 路由器响应'],
    ['no UPnP router answered: forward the ports by hand or turn UPnP on in the router', 'kein UPnP-Router hat geantwortet: Leite die Ports selbst weiter oder schalte UPnP im Router ein', '没有 UPnP 路由器响应：请手动转发端口，或在路由器中开启 UPnP'],

    // Health lines the host words (src/web/stream_health.hpp).
    ['Video sending has stopped. Check the TV and the running game before reconnecting.',
      'Der Videoversand steht still. Prüfe Fernseher und Spiel vor dem erneuten Verbinden.',
      '视频发送已停止。请在重新连接前检查电视和正在运行的游戏。'],
    ['The host measured 0 kbit/s on three consecutive checks.',
      'Der Host hat dreimal in Folge 0 kbit/s gemessen.', '主机连续三次测得 0 kbit/s。'],
    ['Many lost frames: the device keeps asking for a new picture, so the host keeps sending keyframes. A lower resolution or bitrate helps.',
      'Viele verlorene Frames: Das Gerät fordert immer wieder ein neues Bild an, deshalb sendet der Host laufend Keyframes. Eine niedrigere Auflösung oder Bitrate hilft.',
      '丢帧较多：设备不断请求新画面，主机端因此持续发送关键帧。降低分辨率或码率会有帮助。'],
    ['Many lost frames: the device keeps asking for a new picture, so the host keeps sending keyframes. A lower resolution or bitrate helps. The host also sends far more video than was asked for.',
      'Viele verlorene Frames: Das Gerät fordert immer wieder ein neues Bild an, deshalb sendet der Host laufend Keyframes. Eine niedrigere Auflösung oder Bitrate hilft. Der Host sendet außerdem weit mehr Videodaten als angefordert.',
      '丢帧较多：设备不断请求新画面，主机端因此持续发送关键帧。降低分辨率或码率会有帮助。此外，主机端发送的视频数据远超请求值。'],
    ['The host sends far more video than was asked for. Keyframes sent again and again after lost frames can cause that; a lower bitrate helps if the picture stutters.',
      'Der Host sendet weit mehr Videodaten als angefordert. Wiederholte Keyframes nach verlorenen Frames können das verursachen; wenn das Bild ruckelt, hilft eine niedrigere Bitrate.',
      '主机端发送的视频数据远超请求值。丢帧后反复发送关键帧可能导致这种情况；如果画面卡顿，降低码率会有帮助。'],

    // Players.
    ['Plays', 'Spielt', '游玩中'],
    ['Plays as', 'Spielt als', '使用用户'],
    ['Holds', 'Belegt', '占用'],
    ['Passed', 'Weitergegeben', '已转交'],
    ['Passed:', 'Weitergegeben:', '已转交：'],
    ['Watches', 'Schaut zu', '观看中'],
    ['Watches:', 'Schaut zu:', '观看中：'],
    ['Watching', 'Zuschauer', '观看者'],
    ['Input waits', 'Eingabe wartet', '输入等待中'],
    ['Nobody is streaming', 'Niemand streamt', '无人串流'],
    ['Nobody is streaming.', 'Niemand streamt.', '当前无人串流。'],
    ['Nobody is only watching.', 'Niemand schaut nur zu.', '没有仅观看的设备。'],
    ['On the PS5', 'Auf der PS5', 'PS5 当前画面'],
    ['PS5 home or system menu', 'PS5-Startbildschirm oder Systemmenü', 'PS5 主画面或系统菜单'],
    ['Foreground unavailable', 'Vordergrund unbekannt', '无法获取当前画面'],
    ["This host doesn't report who plays as what yet. A newer ProsperoSunshine shows here which stream's controller plays as which profile, and how each connection does.",
      'Dieser Host meldet noch nicht, wer als wer spielt. Ein neueres ProsperoSunshine zeigt hier, welcher Stream-Controller als welches Profil spielt und wie es um die Verbindungen steht.',
      '此主机端尚不能报告各玩家使用的用户。较新版本的 ProsperoSunshine 会在此显示每个串流控制器使用的用户及各连接状况。'],
    ['Profiles', 'Profile', '用户'],
    ["Who plays as each console profile now. While a stream's controller plays as a profile, a game may ignore a controller at the console that plays as the same profile.",
      'Wer gerade als welches Konsolenprofil spielt. Solange ein Stream-Controller als ein Profil spielt, ignoriert ein Spiel womöglich einen Controller an der Konsole, der als dasselbe Profil spielt.',
      '当前各主机用户的使用情况。当串流控制器使用某个用户时，游戏可能会忽略主机旁使用同一用户的控制器。'],
    ['The console reported no profiles.', 'Die Konsole hat keine Profile gemeldet.', '主机未报告任何用户。'],
    ['In front', 'Im Vordergrund', '当前用户'],
    ['The profile whose home screen or game the TV shows', 'Das Profil, dessen Startbildschirm oder Spiel der Fernseher zeigt', '电视正在显示该用户的主画面或游戏'],
    ['Signed in by the host', 'Vom Host angemeldet', '由主机端登录'],
    ['The host signed it in for a stream, and signs it out 45 s after its last stream controller left', 'Der Host hat es für einen Stream angemeldet und meldet es 45 s nach dem letzten Stream-Controller wieder ab', '主机端为串流登录了该用户，最后一个串流控制器离开 45 秒后将其注销'],
    ['Kept signed in', 'Bleibt angemeldet', '保持登录'],
    ['The host signed it in for a stream and left it signed in because it was in front', 'Der Host hat es für einen Stream angemeldet und angemeldet gelassen, weil es im Vordergrund war', '主机端为串流登录了该用户，因其位于前台而保持登录'],
    ['Signed in', 'Angemeldet', '已登录'],
    ['Not signed in', 'Nicht angemeldet', '未登录'],
    ['Sign-in unknown', 'Anmeldestatus unbekannt', '登录状态未知'],
    ['signs out soon', 'wird bald abgemeldet', '即将注销'],
    ['its device no longer streams', 'sein Gerät streamt nicht mehr', '其设备已停止串流'],
    ["input waits: no game in front, and this profile can't use the console menus", 'Eingabe wartet: Kein Spiel im Vordergrund, und dieses Profil darf die Konsolenmenüs nicht bedienen', '输入等待中：当前没有游戏在前台，且此用户无权操作主机菜单'],
    ['Show its stream', 'Seinen Stream anzeigen', '查看其串流'],
    ['no input yet', 'noch keine Eingabe', '尚无输入'],
    ['host controller', 'Host-Controller', '主控制器'],
    ['The first device to bring a controller: it has PS and Create unless the console menus are set per profile', 'Das erste Gerät mit Controller: Es hat PS und Create, sofern die Konsolenmenüs nicht pro Profil festgelegt sind', '第一个接入控制器的设备：除非按用户设置了主机菜单权限，否则它可使用 PS 和 Create 键'],
    ['PS menu', 'PS-Menü', 'PS 菜单'],
    ['This stream controller can use PS and Create', 'Dieser Stream-Controller kann PS und Create nutzen', '此串流控制器可使用 PS 和 Create 键'],
    ['Controller at the console', 'Controller an der Konsole', '主机旁的控制器'],
    ['a stream on this profile only watches', 'ein Stream auf diesem Profil schaut nur zu', '使用此用户的串流只能观看'],
    ['No stream controller', 'Kein Stream-Controller', '没有串流控制器'],
    ['a controller at the console can play as it', 'ein Controller an der Konsole kann als dieses Profil spielen', '主机旁的控制器可以使用此用户'],
    ['At the console', 'An der Konsole', '在主机旁'],
    ['signed in there, no controller on it: a stream can play as it', 'dort angemeldet, ohne Controller: Ein Stream kann als dieses Profil spielen', '已在主机上登录但未接控制器：串流可以使用此用户'],
    ['signed in there; a controller at the console can play as it', 'dort angemeldet; ein Controller an der Konsole kann als dieses Profil spielen', '已在主机上登录；主机旁的控制器可以使用此用户'],
    ['No ping readings yet: the stream has just started.', 'Noch keine Ping-Werte: Der Stream hat gerade begonnen.', '尚无延迟数据：串流刚刚开始。'],
    ['no ping reading', 'kein Ping-Wert', '无延迟数据'],
    ['no new picture asked for', 'kein neues Bild angefordert', '未请求新画面'],
    ["Counts the device's requests for a new picture and its reports of lost frames", 'Zählt die Anforderungen neuer Bilder und die Meldungen verlorener Frames des Geräts', '统计设备请求新画面和报告丢帧的次数'],
    ["Round trip of the stream's control connection", 'Laufzeit der Steuerverbindung des Streams', '串流控制连接的往返延迟'],
    ['ping unknown', 'Ping unbekannt', '延迟未知'],
    ['high', 'hoch', '偏高'],
    ['Internet', 'Internet', '互联网'],
    ['Small packets', 'Kleine Pakete', '小数据包'],
    ['Standard packets', 'Standardpakete', '标准数据包'],
    ['Moonlight chooses the packet size. The network path is unknown.', 'Moonlight wählt die Paketgröße. Der Netzwerkweg ist unbekannt.', 'Moonlight 选择数据包大小。网络路径未知。'],
    ['size unknown', 'Größe unbekannt', '分辨率未知'],
    ['Release controller', 'Controller entfernen', '释放控制器'],
    ['Take its controllers off the console; the stream goes on', 'Entfernt seine Controller von der Konsole; der Stream läuft weiter', '从主机上移除其控制器；串流继续'],
    ['Problems', 'Probleme', '问题'],
    ['Problem:', 'Problem:', '问题：'],
    ['its device is set to watch only (Devices, Profiles).', 'sein Gerät ist auf Nur-Zuschauen eingestellt (Geräte, Profile).', '其设备被设为仅观看（“设备”→“用户”）。'],
    ['its controller was released from this page. It comes back at its next button press.', 'sein Controller wurde über diese Seite entfernt. Beim nächsten Tastendruck kommt er zurück.', '其控制器已从本页面释放，下次按键时重新接入。'],
    ['the console asks who uses its controller. The player answers on the stream.', 'die Konsole fragt, wer seinen Controller benutzt. Der Spieler antwortet im Stream.', '主机正在询问谁在使用其控制器，请玩家在串流画面中选择。'],
    ["its controller is on the console, but the host doesn't know which profile it plays as.", 'sein Controller ist an der Konsole, aber der Host weiß nicht, als welches Profil er spielt.', '其控制器已接入主机，但主机端不知道它使用哪个用户。'],
    ['no profile is free for its controller: none is set, all are taken, someone signed it in at the console, or a controller at the console plays as it. A button press tries again. With Take over on (Settings, Controller), holding Up+Triangle 2 s takes a profile from a controller at the console.',
      'für seinen Controller ist kein Profil frei: Keines ist festgelegt, alle sind belegt, jemand hat es an der Konsole angemeldet oder ein Controller an der Konsole spielt als dieses Profil. Ein Tastendruck versucht es erneut. Ist „Übernehmen“ an (Einstellungen, Controller), holt 2 s langes Halten von Oben+Dreieck das Profil von einem Controller an der Konsole.',
      '没有可供其控制器使用的用户：未指定用户、用户均被占用、有人在主机上登录了该用户，或主机旁的控制器正在使用它。按任意键可重试。开启“接管”（“设置”→“控制器”）后，按住上+△ 2 秒可从主机旁的控制器接过用户。'],
    ["its controller hasn't been used yet. It joins at its first button press.", 'sein Controller wurde noch nicht benutzt. Er kommt beim ersten Tastendruck dazu.', '其控制器尚未使用过，首次按键时接入。'],
    ['it has no controller.', 'es hat keinen Controller.', '它没有控制器。'],
    ["The console asks who uses one of its controllers. The player answers on the stream.", 'Die Konsole fragt, wer einen seiner Controller benutzt. Der Spieler antwortet im Stream.', '主机正在询问谁在使用它的某个控制器，请玩家在串流画面中选择。'],
    ["The host doesn't know which profile one of its controllers plays as.", 'Der Host weiß nicht, als welches Profil einer seiner Controller spielt.', '主机端不知道它的某个控制器使用哪个用户。'],
    ["One more controller hasn't been used yet. It joins at its first button press.", 'Ein weiterer Controller wurde noch nicht benutzt. Er kommt beim ersten Tastendruck dazu.', '另有一个控制器尚未使用过，首次按键时接入。'],
    ['Controller request', 'Controller-Anfrage', '控制器请求'],
    ['On the controller: hold Up+Square for 3 s to accept, tap Down+Square to decline.', 'Am Controller: Oben+Quadrat 3 s halten zum Annehmen, Unten+Quadrat antippen zum Ablehnen.', '在控制器上：按住上+□ 3 秒接受，轻按下+□ 拒绝。'],
    ['Accept', 'Annehmen', '接受'],
    ['Decline', 'Ablehnen', '拒绝'],
    ['Controller passed', 'Controller weitergegeben', '控制器已转交'],
    ['On the controller: tap Up+Square to take it back.', 'Am Controller: Oben+Quadrat antippen, um ihn zurückzuholen.', '在控制器上：轻按上+□ 收回。'],
    ['Take back', 'Zurückholen', '收回'],
    ['a controller request waits', 'eine Controller-Anfrage wartet', '有控制器请求等待处理'],
    ['See Players', 'Zu den Spielern', '查看玩家'],
    ['A device', 'Ein Gerät', '某设备'],
    ["A device the host doesn't know", 'Ein dem Host unbekanntes Gerät', '主机端未知的设备'],
    ["A controller of a device the host doesn't know", 'Ein Controller eines dem Host unbekannten Geräts', '主机端未知设备的控制器'],
    ['its profile', 'sein Profil', '其用户'],

    // Devices, menus, dialogs.
    ['Paired devices', 'Gekoppelte Geräte', '已配对设备'],
    ["Follow the output's size: a 1440p or 4K stream goes on at 1080p when a game switches the console to 120 Hz, which takes neither, and goes back once the output takes its size again. Off by default: some clients can't follow a size change, and Moonlight on Windows shows a broken picture.",
      'Ausgabegröße folgen: Ein 1440p- oder 4K-Stream läuft in 1080p weiter, wenn ein Spiel die Konsole auf 120 Hz umschaltet, wo beides nicht geht, und kehrt zurück, sobald die Ausgabe seine Größe wieder zulässt. Standardmäßig aus: Manche Clients verkraften keinen Größenwechsel, und Moonlight unter Windows zeigt ein kaputtes Bild.',
      '跟随输出分辨率：当游戏将主机切换到 120 Hz（不支持 1440p 和 4K）时，1440p 或 4K 串流以 1080p 继续，输出恢复支持后切回原分辨率。默认关闭：部分客户端无法处理分辨率变化，Windows 版 Moonlight 会显示花屏。'],
    ['Console menus', 'Konsolenmenüs', '主机菜单'],
    ['Which profiles reach the console\'s own menus from Moonlight: PS and Create, "PS5 Screen", and the home screen once a game ends. Lend the console and a friend plays their game, without opening Settings, updating the system or signing in to PSN.',
      'Welche Profile von Moonlight aus die Menüs der Konsole erreichen: PS und Create, „PS5 Screen“ und den Startbildschirm nach Spielende. So kannst du die Konsole verleihen: Freunde spielen ihr Spiel, ohne die Einstellungen zu öffnen, das System zu aktualisieren oder sich im PSN anzumelden.',
      '哪些用户可以从 Moonlight 操作主机自身的菜单：PS 和 Create 键、“PS5 Screen”以及游戏结束后的主画面。出借主机时，朋友只能玩游戏，无法打开设置、更新系统或登录 PSN。'],
    ['Choose profiles', 'Profile wählen', '选择用户'],
    ['Only these profiles', 'Nur diese Profile', '仅限这些用户'],
    ['Moonlight shows a PS5 Screen for each ticked profile, and the first controller plays as the one picked; in a game started from the list, and for every further controller, it is the next ticked profile that is free. A player switches to the next one with Ctrl+Backspace on a keyboard, or by holding L1+L2+R1+R2 for two seconds on a controller; once it has gone round all of them, it waits 20 seconds before switching again. That controller starts there next time. With none ticked the device can watch, but its controllers don\'t join.',
      'Moonlight zeigt für jedes angehakte Profil einen „PS5 Screen“, und der erste Controller spielt als das gewählte; in einem aus der Liste gestarteten Spiel und für jeden weiteren Controller ist es das nächste freie angehakte Profil. Zum nächsten wechselt man mit Strg+Rücktaste auf der Tastatur oder durch zwei Sekunden langes Halten von L1+L2+R1+R2 am Controller; nach einer vollen Runde wartet es 20 Sekunden, bevor erneut gewechselt wird. Beim nächsten Mal beginnt der Controller dort. Ist keines angehakt, kann das Gerät zuschauen, aber seine Controller spielen nicht mit.',
      'Moonlight 会为每个勾选的用户显示一个“PS5 Screen”，第一个控制器使用所选用户；从列表启动游戏时以及其余控制器，则使用下一个空闲的勾选用户。在键盘上按 Ctrl+Backspace，或在控制器上按住 L1+L2+R1+R2 两秒可切换到下一个用户；轮换一圈后需等待 20 秒才能再次切换。下次该控制器将从这里开始。若一个都不勾选，设备可以观看，但其控制器不会加入。'],
    ['Can choose freely', 'Freie Wahl', '可自由选择'],
    ['Risky', 'Riskant', '有风险'],
    ["Moonlight shows a PS5 Screen for every profile on the console, and this device plays as the one picked, with its games, saves and trophies. The games and the plain PS5 Screen stay in the list too: from those, its first controller plays as the console's user when this device is the host (its controller came first) and no more than one profile is signed in, and only watches otherwise. For a device you trust: saving this marks it trusted.",
      'Moonlight zeigt für jedes Profil der Konsole einen „PS5 Screen“, und dieses Gerät spielt als das gewählte, mit dessen Spielen, Spielständen und Trophäen. Die Spiele und der einfache „PS5 Screen“ bleiben ebenfalls in der Liste: Von dort spielt der erste Controller als Benutzer der Konsole, wenn dieses Gerät der Host ist (sein Controller kam zuerst) und höchstens ein Profil angemeldet ist, sonst schaut er nur zu. Für ein Gerät, dem du vertraust: Speichern markiert es als vertrauenswürdig.',
      'Moonlight 会为主机上的每个用户显示一个“PS5 Screen”，此设备使用所选用户及其游戏、存档和奖杯。游戏和普通的“PS5 Screen”也保留在列表中：从这些入口启动时，若此设备是主控设备（其控制器最先接入）且登录的用户不超过一个，第一个控制器以主机当前用户游玩，否则只能观看。仅用于你信任的设备：保存后即标记为受信任。'],
    ['Decide later', 'Später entscheiden', '以后再定'],
    ['Cancel', 'Abbrechen', '取消'],
    ['Save', 'Speichern', '保存'],
    ['Which profiles reach the console\'s menus from Moonlight? This counts for devices with profiles of their own; one that can choose freely keeps the host\'s rule (see "As before").',
      'Welche Profile erreichen von Moonlight aus die Konsolenmenüs? Das gilt für Geräte mit eigenen Profilen; eines mit freier Wahl behält die Regel des Hosts (siehe „Wie bisher“).',
      '哪些用户可以从 Moonlight 操作主机菜单？此设置适用于指定了用户的设备；可自由选择的设备沿用主机端的规则（见“保持原样”）。'],
    ['A controller playing as a ticked profile has PS and Create (F1 and F2 on a keyboard, a held Select on a phone), and a device with a ticked profile gets "PS5 Screen". A controller playing as another profile only plays: it has no PS or Create, and while no game is in front its buttons do nothing.',
      'Ein Controller, der als angehaktes Profil spielt, hat PS und Create (F1 und F2 auf der Tastatur, gehaltenes Select auf dem Handy), und ein Gerät mit angehaktem Profil bekommt „PS5 Screen“. Ein Controller mit einem anderen Profil spielt nur: ohne PS und Create, und ohne Spiel im Vordergrund tun seine Tasten nichts.',
      '使用勾选用户的控制器可使用 PS 和 Create 键（键盘上为 F1 和 F2，手机上为长按 Select），拥有勾选用户的设备会获得“PS5 Screen”。使用其他用户的控制器只能玩游戏：没有 PS 和 Create 键，且没有游戏在前台时按键无效。'],
    ['As before', 'Wie bisher', '保持原样'],
    ["The host's controller has PS and Create whichever profile it plays as (every controller with PS for all players), and every device gets \"PS5 Screen\".",
      'Der Controller des Hosts hat PS und Create, egal als welches Profil er spielt (mit „PS für alle Spieler“ jeder Controller), und jedes Gerät bekommt „PS5 Screen“.',
      '主控制器无论使用哪个用户都可使用 PS 和 Create 键（开启“所有玩家可用 PS 键”时每个控制器都可以），每个设备都会获得“PS5 Screen”。'],
    ['Unpairing as well keeps the device out until it pairs again with a new PIN.', 'Wird das Gerät auch entkoppelt, bleibt es draußen, bis es sich mit einer neuen PIN erneut koppelt.', '如果同时取消配对，设备需用新的 PIN 重新配对后才能连接。'],
    ['End and unpair', 'Beenden und entkoppeln', '结束并取消配对'],
    ['Only end stream', 'Nur Stream beenden', '仅结束串流'],
    ['No device is paired yet.', 'Noch kein Gerät gekoppelt.', '尚未配对任何设备。'],
    ['not streamed yet', 'noch nicht gestreamt', '尚未串流过'],
    ['streaming', 'streamt', '串流中'],
    ['Rename', 'Umbenennen', '重命名'],
    ['Unpair', 'Entkoppeln', '取消配对'],
    ['Trusted', 'Vertrauenswürdig', '受信任'],
    ['Stop trusting', 'Nicht mehr vertrauen', '取消信任'],
    ['I trust this device', 'Ich vertraue diesem Gerät', '我信任此设备'],
    ['Why?', 'Warum?', '原因'],
    ['profiles not set', 'Profile nicht festgelegt', '未指定用户'],
    ['Spectator', 'Zuschauer', '仅观看'],
    ['can choose any profile on the console', 'kann jedes Profil der Konsole wählen', '可选择主机上的任意用户'],
    ['not set yet, can choose any profile in Moonlight', 'noch nicht festgelegt, kann in Moonlight jedes Profil wählen', '尚未指定，可在 Moonlight 中选择任意用户'],
    ["none, it can watch but its controllers don't join", 'keine, es kann zuschauen, aber seine Controller spielen nicht mit', '无，可以观看，但其控制器不会加入'],
    ['Whoever holds this device can pick any profile on the console in Moonlight, yours included, and load, overwrite or delete its saves.',
      'Wer dieses Gerät in der Hand hat, kann in Moonlight jedes Profil der Konsole wählen, auch deines, und dessen Spielstände laden, überschreiben oder löschen.',
      '持有此设备的人可以在 Moonlight 中选择主机上的任意用户（包括你的），并读取、覆盖或删除其存档。'],
    ['Until its profiles are chosen, this device works as "Can choose freely": Moonlight shows a PS5 Screen for every profile on top of the games, and any can be picked, yours included.',
      'Solange keine Profile gewählt sind, gilt für dieses Gerät „Freie Wahl“: Moonlight zeigt neben den Spielen für jedes Profil einen „PS5 Screen“, und jedes kann gewählt werden, auch deines.',
      '在指定用户之前，此设备按“可自由选择”处理：Moonlight 除游戏外还为每个用户显示一个“PS5 Screen”，任何用户都可选择，包括你的。'],
    ["This device can only watch: its controllers don't join and its keyboard doesn't reach the console. Tick a profile in Profiles so it can play.",
      'Dieses Gerät kann nur zuschauen: Seine Controller spielen nicht mit, und seine Tastatur erreicht die Konsole nicht. Hake unter „Profile“ ein Profil an, damit es spielen kann.',
      '此设备只能观看：其控制器不会加入，键盘输入也不会传到主机。在“用户”中勾选一个用户即可游玩。'],
    ["Go on at 1080p when the console takes 4K away (120 Hz games). Some clients can't follow a size change: Moonlight on Windows shows a broken picture.",
      'In 1080p weiterlaufen, wenn die Konsole 4K wegnimmt (120-Hz-Spiele). Manche Clients verkraften keinen Größenwechsel: Moonlight unter Windows zeigt ein kaputtes Bild.',
      '当主机无法提供 4K（120 Hz 游戏）时以 1080p 继续。部分客户端无法处理分辨率变化：Windows 版 Moonlight 会显示花屏。'],
    ["Follow the output's size", 'Ausgabegröße folgen', '跟随输出分辨率'],
    ["Follow the output's size (default)", 'Ausgabegröße folgen (Standard)', '跟随输出分辨率（默认）'],
    ['The new device', 'Das neue Gerät', '新设备'],
    ['this device', 'dieses Gerät', '此设备'],
    ['Which console profiles does this device play as? You can change this later in Devices.', 'Als welche Konsolenprofile spielt dieses Gerät? Du kannst das später unter Geräte ändern.', '此设备使用哪些主机用户？以后可在“设备”中更改。'],
    ['Which console profiles does this device play as?', 'Als welche Konsolenprofile spielt dieses Gerät?', '此设备使用哪些主机用户？'],
    ['Guest (Quick Play)', 'Gast (Schnellstart)', '访客（快速游玩）'],
    ['a one-time guest, no savegames are kept. Coming later: for now, create up to four guest profiles on the console, one per controller, and tick them below',
      'ein einmaliger Gast ohne gespeicherte Spielstände. Kommt später: Lege vorerst bis zu vier Gastprofile auf der Konsole an, eines pro Controller, und hake sie unten an',
      '一次性访客，不保留存档。即将推出：目前请在主机上创建最多四个访客用户（每个控制器一个），并在下方勾选'],
    ['The profiles are not set yet: until then this device can play as any profile, picked in Moonlight.', 'Die Profile sind noch nicht festgelegt: Bis dahin kann dieses Gerät als jedes in Moonlight gewählte Profil spielen.', '尚未指定用户：在此之前，此设备可以使用在 Moonlight 中选择的任意用户。'],
    ['The profiles were saved.', 'Die Profile wurden gespeichert.', '用户设置已保存。'],
    ['The profiles were saved, and the device is trusted.', 'Die Profile wurden gespeichert, und dem Gerät wird vertraut.', '用户设置已保存，设备已设为受信任。'],
    ["Anyone using this device can play as any profile on this console, picked in Moonlight, or as the console's own user from a game. Choose this only for a device you trust as much as the console itself.",
      'Wer dieses Gerät benutzt, kann als jedes in Moonlight gewählte Profil dieser Konsole spielen oder aus einem Spiel heraus als Benutzer der Konsole. Wähle das nur für ein Gerät, dem du so sehr vertraust wie der Konsole selbst.',
      '使用此设备的任何人都能以在 Moonlight 中选择的任意用户游玩，或从游戏入口以主机当前用户游玩。仅对你像信任主机一样信任的设备选择此项。'],
    ["No profile: this device can watch, but its controllers don't join the game.", 'Kein Profil: Dieses Gerät kann zuschauen, aber seine Controller spielen nicht mit.', '未勾选用户：此设备可以观看，但其控制器不会加入游戏。'],
    ["Not chosen yet: as before, the host's controller has PS and Create whichever profile it plays as, and every device gets \"PS5 Screen\".",
      'Noch nicht gewählt: Wie bisher hat der Controller des Hosts PS und Create, egal als welches Profil er spielt, und jedes Gerät bekommt „PS5 Screen“.',
      '尚未设置：与以前一样，主控制器无论使用哪个用户都可使用 PS 和 Create 键，每个设备都会获得“PS5 Screen”。'],
    ["No profile: controllers of devices with profiles of their own have no PS or Create, and those devices don't get \"PS5 Screen\".",
      'Kein Profil: Controller von Geräten mit eigenen Profilen haben weder PS noch Create, und diese Geräte bekommen keinen „PS5 Screen“.',
      '未勾选用户：指定了用户的设备，其控制器没有 PS 和 Create 键，这些设备也不会获得“PS5 Screen”。'],
    ["Whoever holds the host's controller reaches the console's menus, also a friend whose controller came first.",
      'Wer den Controller des Hosts hat, erreicht die Konsolenmenüs, auch Freunde, deren Controller zuerst da war.',
      '持有主控制器的人都能操作主机菜单，控制器最先接入的朋友也一样。'],
    ["No controller of a device with profiles of its own reaches the console's menus. Devices that can choose freely keep the host's rule.",
      'Kein Controller eines Geräts mit eigenen Profilen erreicht die Konsolenmenüs. Geräte mit freier Wahl behalten die Regel des Hosts.',
      '指定了用户的设备，其控制器均无法操作主机菜单。可自由选择的设备沿用主机端的规则。'],
    ['Saved. It counts within a second, also for streams running now.', 'Gespeichert. Gilt innerhalb einer Sekunde, auch für laufende Streams.', '已保存。一秒内生效，对正在进行的串流同样有效。'],
    ['The stream was ended and the device unpaired.', 'Der Stream wurde beendet und das Gerät entkoppelt.', '串流已结束，设备已取消配对。'],
    ['The stream was ended.', 'Der Stream wurde beendet.', '串流已结束。'],
    ['The pairing request was denied.', 'Die Kopplungsanfrage wurde abgelehnt.', '已拒绝配对请求。'],
    ['New name for this device:', 'Neuer Name für dieses Gerät:', '此设备的新名称：'],
    ['The device was renamed.', 'Das Gerät wurde umbenannt.', '设备已重命名。'],
    ['The device was unpaired.', 'Das Gerät wurde entkoppelt.', '设备已取消配对。'],
    ['Paired.', 'Gekoppelt.', '配对成功。'],
    ["This notice won't show again for these devices.", 'Dieser Hinweis erscheint für diese Geräte nicht mehr.', '对这些设备将不再显示此提示。'],

    // Apps, keyboard and mouse.
    ["Some apps can change the console: a store installs, updates or removes games. Hide them from devices you don't trust: such a device doesn't see a hidden app in Moonlight, and can't start or resume it, even from a list it saved before. Trusted devices see every app. PS5 Screen isn't hidden here: Console menus, in Devices, decides who gets it.",
      'Manche Apps können die Konsole verändern: Ein Store installiert, aktualisiert oder entfernt Spiele. Verberge sie vor Geräten, denen du nicht vertraust: Ein solches Gerät sieht eine verborgene App nicht in Moonlight und kann sie weder starten noch fortsetzen, auch nicht aus einer früher gespeicherten Liste. Vertrauenswürdige Geräte sehen alle Apps. „PS5 Screen“ wird hier nicht verborgen: Wer ihn bekommt, legst du unter Geräte bei den Konsolenmenüs fest.',
      '有些应用可以改动主机：应用商店会安装、更新或删除游戏。对不信任的设备隐藏它们：这类设备在 Moonlight 中看不到被隐藏的应用，也无法启动或继续运行，即使使用之前保存的列表也不行。受信任的设备可以看到所有应用。“PS5 Screen”不在此处隐藏：由“设备”中的“主机菜单”决定谁能使用。'],
    ['No device is trusted yet, so a hidden app is hidden from every device. Trust yours under its badge in',
      'Noch keinem Gerät wird vertraut, eine verborgene App ist also vor allen Geräten verborgen. Vertraue deinem über sein Schildchen unter',
      '尚无受信任的设备，因此隐藏的应用对所有设备隐藏。信任你的设备请点击其标签，位置：'],
    ['Trusted, sees every app:', 'Vertrauenswürdig, sieht alle Apps:', '受信任，可见所有应用：'],
    ['. A trusted device limited to some profiles later counts as not trusted here. Change trust in',
      '. Wird ein vertrauenswürdiges Gerät später auf bestimmte Profile beschränkt, gilt es hier als nicht vertrauenswürdig. Vertrauen ändern unter',
      '。受信任的设备之后若被限定到部分用户，在此视为不受信任。更改信任请到'],
    ['No game or app is installed.', 'Kein Spiel und keine App installiert.', '未安装任何游戏或应用。'],
    ['hidden', 'verborgen', '已隐藏'],
    ['Hide', 'Verbergen', '隐藏'],
    ['Show to all', 'Allen zeigen', '对所有设备显示'],
    ['Every device sees it again', 'Alle Geräte sehen sie wieder', '所有设备将重新看到它'],
    ['Only trusted devices see it', 'Nur vertrauenswürdige Geräte sehen sie', '仅受信任的设备可见'],
    ['Keyboard and mouse', 'Tastatur und Maus', '键盘和鼠标'],
    ["A device without a controller plays with its keyboard and mouse as a controller of its own, and each game can have its keys: those of racing games, shooters, fighting games and so on. Automatic is what the game gets without a choice here: with Keys by game on, the profile the host's title map has for it, else the default profile. A change counts within a few seconds of the next key or mouse input, for the game in front too. Profiles of your own go into keyboard_profiles.txt next to sunshine.conf and show up here.",
      'Ein Gerät ohne Controller spielt mit Tastatur und Maus als eigenem Controller, und jedes Spiel kann seine eigene Belegung haben: für Rennspiele, Shooter, Kampfspiele und so weiter. „Automatisch“ ist, was das Spiel ohne Wahl hier bekommt: mit „Tasten je Spiel“ das Profil aus der Titelliste des Hosts, sonst das Standardprofil. Eine Änderung gilt wenige Sekunden nach der nächsten Tasten- oder Mauseingabe, auch für das laufende Spiel. Eigene Profile kommen in keyboard_profiles.txt neben sunshine.conf und erscheinen hier.',
      '没有控制器的设备用键盘和鼠标充当控制器，每个游戏可使用不同的键位：竞速、射击、格斗等。“自动”是未在此指定时游戏使用的方案：开启“按游戏选键位”时使用主机端游戏列表中的方案，否则使用默认方案。更改后在下一次键鼠输入的几秒内生效，对当前游戏也有效。自定义方案写入 sunshine.conf 旁的 keyboard_profiles.txt，并会显示在这里。'],
    ['Keyboard and mouse as a controller is off (keyboard_mouse_pad = 0 in sunshine.conf): these choices count once it is on again.',
      'Tastatur und Maus als Controller ist aus (keyboard_mouse_pad = 0 in sunshine.conf): Diese Auswahl gilt, sobald es wieder an ist.',
      '键鼠模拟控制器已关闭（sunshine.conf 中 keyboard_mouse_pad = 0）：重新开启后这些选择才生效。'],
    ['chosen here', 'hier gewählt', '在此指定'],
    ['title map', 'Titelliste', '游戏列表'],
    ['default profile', 'Standardprofil', '默认方案'],

    // Settings: the groups, options and help of the app (app/src/psapp/conf.cpp, experimental_list.h).
    ["They apply when the host starts again. The Experimental switches that depend on the firmware show here, and are changed in the app on the console.",
      'Sie gelten ab dem nächsten Start des Hosts. Die experimentellen Schalter, die von der Firmware abhängen, werden hier angezeigt und in der App auf der Konsole geändert.',
      '设置在主机端下次启动时生效。取决于固件版本的实验性开关在此仅作显示，请在主机应用中更改。'],
    ['Save and restart host', 'Speichern und Host neu starten', '保存并重启主机端'],
    ['HOST', 'HOST', '主机端'],
    ['PLAYING', 'SPIELEN', '游玩'],
    ['ERROR CORRECTION', 'FEHLERKORREKTUR', '纠错'],
    ['NETWORK', 'NETZWERK', '网络'],
    ['CONTROLLER', 'CONTROLLER', '控制器'],
    ['EXPERIMENTAL', 'EXPERIMENTELL', '实验性功能'],
    ['OTHER', 'SONSTIGES', '其他'],
    ['Host name', 'Hostname', '主机名称'],
    ['The name Moonlight shows.', 'Der Name, den Moonlight anzeigt.', 'Moonlight 中显示的名称。'],
    ['network name', 'Netzwerkname', '网络名称'],
    ['Log level', 'Protokollstufe', '日志级别'],
    ['Detail in sunshine.log; the kernel log stays at Info.', 'Ausführlichkeit von sunshine.log; das Kernel-Log bleibt bei Info.', 'sunshine.log 的详细程度；内核日志保持 Info 级别。'],
    ['Verbose', 'Ausführlich', '详细'],
    ['Debug', 'Debug', '调试'],
    ['Info', 'Info', '信息'],
    ['Warning', 'Warnung', '警告'],
    ['Error', 'Fehler', '错误'],
    ['Fatal', 'Fatal', '致命'],
    ['None', 'Keine', '无'],
    ["Moonlight's ports count from here.", 'Die Ports von Moonlight zählen ab hier.', 'Moonlight 使用的端口以此为起点。'],
    ['UPnP port forwarding', 'UPnP-Portweiterleitung', 'UPnP 端口转发'],
    ["On: the host asks the router to forward Moonlight's ports, so devices outside your network can connect. The web page shows the result.",
      'An: Der Host bittet den Router, die Moonlight-Ports weiterzuleiten, damit sich Geräte von außerhalb verbinden können. Die Webseite zeigt das Ergebnis.',
      '开启：主机端请求路由器转发 Moonlight 端口，使网络外部的设备可以连接。结果显示在本页面。'],
    ['Pair over the internet', 'Koppeln über das Internet', '允许经互联网配对'],
    ['Off: devices pair at home, on the same network or over Tailscale. On: also from the internet, where only the four-digit PIN guards it.',
      'Aus: Geräte koppeln zu Hause, im selben Netzwerk oder über Tailscale. An: auch aus dem Internet, wo nur die vierstellige PIN schützt.',
      '关闭：设备只能在同一网络内或通过 Tailscale 配对。开启：也可经互联网配对，此时仅靠四位 PIN 保护。'],
    ['LAN encryption', 'LAN-Verschlüsselung', '局域网加密'],
    ['Encrypts the stream in the local network.', 'Verschlüsselt den Stream im lokalen Netzwerk.', '在局域网内加密串流。'],
    ['Internet encryption', 'Internet-Verschlüsselung', '互联网加密'],
    ['The same for clients outside it.', 'Dasselbe für Clients außerhalb davon.', '对局域网外客户端的同样设置。'],
    ['Off', 'Aus', '关'],
    ['On', 'An', '开'],
    ['Optional', 'Optional', '可选'],
    ['Required', 'Erforderlich', '强制'],
    ['Ping timeout (ms)', 'Ping-Timeout (ms)', '超时时间（毫秒）'],
    ['Ends a stream whose client went silent.', 'Beendet einen Stream, dessen Client verstummt ist.', '客户端无响应时结束串流。'],
    ['Quit closes game', 'Beenden schließt Spiel', '退出时关闭游戏'],
    ['On: quitting in Moonlight also closes the game the stream started or found in front, and unsaved progress is lost.',
      'An: „Beenden“ in Moonlight schließt auch das Spiel, das der Stream gestartet oder im Vordergrund vorgefunden hat; nicht gespeicherter Fortschritt geht verloren.',
      '开启：在 Moonlight 中退出时，同时关闭串流启动或接入时位于前台的游戏，未保存的进度将丢失。'],
    ['PS for all players', 'PS für alle Spieler', '所有玩家可用 PS 键'],
    ["Off: only the host, who plays as the console's user, has PS and Create. On: every player has them, friends online too.",
      'Aus: Nur der Host, der als Benutzer der Konsole spielt, hat PS und Create. An: Alle Spieler haben sie, auch Freunde über das Internet.',
      '关闭：只有以主机当前用户游玩的主控玩家可用 PS 和 Create 键。开启：所有玩家都可用，包括网络上的朋友。'],
    ['At home', 'Zu Hause', '家庭网络'],
    ['Rebuilds lost video. More survives more packet loss but costs bitrate.', 'Stellt verlorene Videodaten wieder her. Mehr übersteht höheren Paketverlust, kostet aber Bitrate.', '用于恢复丢失的视频数据。数值越高越能抵御丢包，但会占用码率。'],
    ['The same for devices over the internet, where more gets lost.', 'Dasselbe für Geräte über das Internet, wo mehr verloren geht.', '经互联网连接的设备的同样设置，那里丢包更多。'],
    ['As at home', 'Wie zu Hause', '与家庭网络相同'],
    ['Vibration', 'Vibration', '振动'],
    ['Native: DualSense haptics where the client plays them, else rumble.', 'Nativ: DualSense-Haptik, wo der Client sie abspielt, sonst Rumble.', '原生：客户端支持时使用 DualSense 触觉反馈，否则使用普通震动。'],
    ['Rumble', 'Rumble', '震动'],
    ['Native', 'Nativ', '原生'],
    ['Vibration level', 'Vibrationsstärke', '振动强度'],
    ['How strong that vibration is. 100 is as measured, 200 twice as strong.', 'Wie stark diese Vibration ist. 100 entspricht der Messung, 200 ist doppelt so stark.', '振动的强弱。100 为实测值，200 为两倍。'],
    ['Trigger knock', 'Trigger-Schlag', '扳机冲击'],
    ['Softens the hard knock some games send when firing. 0 turns it off.', 'Dämpft den harten Schlag, den manche Spiele beim Schießen senden. 0 schaltet ihn ab.', '减弱部分游戏射击时的强烈扳机冲击。0 为关闭。'],
    ['Take over', 'Übernehmen', '接管'],
    ['On: a stream that only watches as a controller at the console has its profile takes it with Up+Triangle held 2 s.',
      'An: Ein Stream, der nur zuschaut, weil ein Controller an der Konsole sein Profil hat, übernimmt es durch 2 s Halten von Oben+Dreieck.',
      '开启：因主机旁的控制器占用其用户而只能观看的串流，可按住上+△ 2 秒接管该用户。'],
    ['HEVC (8 bit)', 'HEVC (8 Bit)', 'HEVC（8 位）'],
    ['Offers HEVC on this firmware. If it fails, H.264 again until the host restarts.', 'Bietet HEVC auf dieser Firmware an. Schlägt es fehl, gilt bis zum Neustart des Hosts wieder H.264.', '在此固件上提供 HEVC。若失败，将改回 H.264，直到主机端重启。'],
    ['HDR (10 bit)', 'HDR (10 Bit)', 'HDR（10 位）'],
    ['Offers HDR, and HEVC with it, on this firmware. If it fails, off until the host restarts.', 'Bietet HDR und damit HEVC auf dieser Firmware an. Schlägt es fehl, ist es bis zum Neustart des Hosts aus.', '在此固件上提供 HDR（连同 HEVC）。若失败，将关闭直到主机端重启。'],
    ['1440p and 4K', '1440p und 4K', '1440p 和 4K'],
    ['Offers modes above 1080p on this firmware. If they fail, 1080p until the host restarts.', 'Bietet Modi über 1080p auf dieser Firmware an. Schlagen sie fehl, gilt bis zum Neustart des Hosts 1080p.', '在此固件上提供高于 1080p 的模式。若失败，将使用 1080p 直到主机端重启。'],
    ['150 Mbit/s', '150 Mbit/s', '150 Mbit/s'],
    ['Raises the bitrate cap from 50 to 150 Mbit/s on this firmware. If it fails, 50 until the host restarts.', 'Hebt auf dieser Firmware die Bitratengrenze von 50 auf 150 Mbit/s an. Schlägt es fehl, gelten bis zum Neustart des Hosts 50.', '在此固件上将码率上限从 50 提高到 150 Mbit/s。若失败，将限制为 50 直到主机端重启。'],
    ['No effect here', 'Hier wirkungslos', '此处无效'],
    ['The encoder keeps its own rate on this firmware, so this switch would change nothing.', 'Auf dieser Firmware behält der Encoder seine eigene Rate; dieser Schalter würde nichts ändern.', '在此固件上编码器使用自身码率，此开关不起作用。'],
    ['Firmware 4.x has no HEVC capture, so this switch would change nothing.', 'Firmware 4.x hat keine HEVC-Aufnahme; dieser Schalter würde nichts ändern.', '固件 4.x 没有 HEVC 采集，此开关不起作用。'],
    ['Firmware 4.x has no HEVC capture, so HDR is not possible and this switch would change nothing.', 'Firmware 4.x hat keine HEVC-Aufnahme, also ist HDR nicht möglich; dieser Schalter würde nichts ändern.', '固件 4.x 没有 HEVC 采集，因此无法使用 HDR，此开关不起作用。'],
    ['Firmware 4.x has no mode above 1080p, so this switch would change nothing.', 'Firmware 4.x hat keinen Modus über 1080p; dieser Schalter würde nichts ändern.', '固件 4.x 没有高于 1080p 的模式，此开关不起作用。'],
    ['Below 1080p', 'Unter 1080p', '低于 1080p'],
    ['Offers 720p, 540p and 360p to clients that ask for less than 1080p. If they fail, 1080p until the host restarts.', 'Bietet Clients, die weniger als 1080p verlangen, 720p, 540p und 360p an. Schlagen sie fehl, gilt bis zum Neustart des Hosts 1080p.', '向请求低于 1080p 的客户端提供 720p、540p 和 360p。若失败，将使用 1080p 直到主机端重启。'],
    ['Verified here', 'Hier geprüft', '此固件已验证'],
    ['Surround', 'Surround', '环绕声'],
    ['5.1 or 7.1 sound for devices that ask for it. The speaker order is not verified yet.', '5.1- oder 7.1-Ton für Geräte, die ihn anfordern. Die Lautsprecherreihenfolge ist noch nicht geprüft.', '向请求的设备提供 5.1 或 7.1 声道。声道顺序尚未验证。'],
    ['Changed in the app on the console.', 'Wird in der App auf der Konsole geändert.', '请在主机应用中更改。'],
    ['Keys by game', 'Tasten je Spiel', '按游戏选键位'],
    ["On: a keyboard and mouse get the keys that suit the game in front, from the host's title map. Apps picks them per game.",
      'An: Tastatur und Maus bekommen die Belegung, die zum laufenden Spiel passt, aus der Titelliste des Hosts. Unter Apps wählst du sie je Spiel.',
      '开启：键鼠按主机端游戏列表使用适合当前游戏的键位。可在“应用”中为各游戏单独选择。'],
    ['Keyboard profile', 'Tastaturprofil', '键位方案'],
    ['The keys a keyboard and mouse play with where nothing picks a profile for the game: Keys by game, or a choice in Apps.',
      'Die Belegung für Tastatur und Maus, wenn weder „Tasten je Spiel“ noch eine Wahl unter Apps ein Profil für das Spiel bestimmt.',
      '当“按游戏选键位”和“应用”中的选择都未为游戏指定方案时，键鼠使用的键位。'],
    ['Standard', 'Standard', '标准'],
    ['Action', 'Action', '动作'],
    ['Shooter', 'Shooter', '射击'],
    ['Driving', 'Rennspiel', '驾驶'],
    ['Fighting', 'Kampfspiel', '格斗'],
    ['Platformer', 'Jump ’n’ Run', '平台跳跃'],
    ['Sports', 'Sport', '体育'],
    ['Mouse speed', 'Mausgeschwindigkeit', '鼠标速度'],
    ["Where the mouse's speed starts on a device that hasn't turned it with Ctrl+Alt and the wheel. 100 is the base speed.",
      'Ausgangsgeschwindigkeit der Maus auf Geräten, die sie nicht mit Strg+Alt und Mausrad verstellt haben. 100 ist die Grundgeschwindigkeit.',
      '尚未用 Ctrl+Alt+滚轮调整过的设备的初始鼠标速度。100 为基准速度。'],
    ['Saved. The host reads its settings when it starts, except those under Controller, which apply within seconds.',
      'Gespeichert. Der Host liest seine Einstellungen beim Start, außer denen unter Controller, die innerhalb von Sekunden gelten.',
      '已保存。主机端在启动时读取设置，“控制器”下的设置除外，它们几秒内即生效。'],
    ['Restart the host now to apply the others? Running streams end.', 'Host jetzt neu starten, um die übrigen anzuwenden? Laufende Streams enden.', '现在重启主机端以应用其他设置？正在进行的串流将结束。'],
    ['Saved. The settings apply when the host starts again.', 'Gespeichert. Die Einstellungen gelten ab dem nächsten Start des Hosts.', '已保存。设置在主机端下次启动时生效。'],
    ['Restart the host? Running streams end.', 'Host neu starten? Laufende Streams enden.', '要重启主机端吗？正在进行的串流将结束。'],
    ['The host is restarting…', 'Der Host startet neu …', '主机端正在重启…'],
    ['The host is back.', 'Der Host ist wieder da.', '主机端已恢复。'],

    // Logs.
    ['Log file', 'Protokolldatei', '日志文件'],
    ['Refresh', 'Aktualisieren', '刷新'],
    ['Download', 'Herunterladen', '下载'],
    ['Download masked', 'Maskiert herunterladen', '下载脱敏版'],
    ['Download raw', 'Unverändert herunterladen', '下载原始文件'],
    ['This is the raw file. It has addresses and game names. To post in an issue, use the report, or "Download masked".',
      'Das ist die unveränderte Datei. Sie enthält Adressen und Spielnamen. Für ein Issue nimm den Bericht oder „Maskiert herunterladen“.',
      '这是原始文件，包含地址和游戏名称。提交 issue 时请使用诊断报告或“下载脱敏版”。'],
    ["The same report as the app's Diagnostics page, without addresses, device names, ids or game titles, so you can paste it into a GitHub issue.",
      'Derselbe Bericht wie auf der Diagnoseseite der App, ohne Adressen, Gerätenamen, IDs oder Spieltitel, sodass du ihn in ein GitHub-Issue einfügen kannst.',
      '与应用“诊断”页面相同的报告，不含地址、设备名称、ID 和游戏名称，可直接粘贴到 GitHub issue 中。'],
    ['Filter the lines shown', 'Angezeigte Zeilen filtern', '筛选显示的行'],
    ['Show only lines with…', 'Nur Zeilen mit …', '仅显示包含…的行'],
    ['Level of the lines shown', 'Stufe der angezeigten Zeilen', '显示行的级别'],
    ['All levels', 'Alle Stufen', '所有级别'],
    ['Info and above', 'Info und höher', '信息及以上'],
    ['Warnings and errors', 'Warnungen und Fehler', '警告和错误'],
    ['Errors only', 'Nur Fehler', '仅错误'],
    ['Log text', 'Protokolltext', '日志内容'],

    // Errors the host answers with (src/web/web_server.cpp).
    ['wrong user name or password', 'Benutzername oder Passwort falsch', '用户名或密码错误'],
    ['too many failed logins', 'zu viele fehlgeschlagene Anmeldungen', '登录失败次数过多'],
    ['not logged in', 'nicht angemeldet', '未登录'],
    ['not from this network', 'nicht aus diesem Netzwerk', '不允许从此网络访问'],
    ['missing request header', 'Anfrage-Header fehlt', '缺少请求头'],
    ['the request is not a JSON object', 'die Anfrage ist kein JSON-Objekt', '请求不是 JSON 对象'],
    ['no random numbers', 'keine Zufallszahlen verfügbar', '无法生成随机数'],
    ['no devices', 'keine Geräte', '没有设备'],
    ['no device', 'kein Gerät', '没有指定设备'],
    ['no picture', 'kein Bild', '没有图片'],
    ['no pairing request', 'keine Kopplungsanfrage', '没有配对请求'],
    ['check the title and hidden', 'Titel und Sichtbarkeit prüfen', '请检查游戏和隐藏设置'],
    ['check the title and profile', 'Titel und Profil prüfen', '请检查游戏和方案'],
    ['check the profiles', 'Profile prüfen', '请检查用户设置'],
    ['check the PIN and the name', 'PIN und Namen prüfen', '请检查 PIN 和名称'],
    ['check the name', 'Namen prüfen', '请检查名称'],
    ['check the action and device', 'Aktion und Gerät prüfen', '请检查操作和设备'],
    ['trusted must be true or false', 'trusted muss true oder false sein', 'trusted 必须为 true 或 false'],
    ['follow must be on, off or unset', 'follow muss on, off oder unset sein', 'follow 必须为 on、off 或 unset'],
    ['unknown log', 'unbekanntes Protokoll', '未知日志'],
    ['no values', 'keine Werte', '没有数值'],
    ['sunshine.conf could not be written', 'sunshine.conf konnte nicht geschrieben werden', '无法写入 sunshine.conf'],
  ];

  const LANGUAGES = ['en', 'de', 'zh-CN'];
  const STORE = 'prospero-language';
  // Longer texts are log lines or names, never ours; it also bounds what the patterns are run on.
  const LONGEST = 1500;
  const dictionary = new Map(STRINGS.map(([en, de, zh]) => [en, [de, zh]]));

  // Sentences with something of the host's or the player's in them: [English, German, Chinese]. In a result, {1} is the
  // capture as it is, {~1} translated if it is one of ours (else as it is), {@1} a name: translated only if it is one of the
  // words the page puts where a name is missing. A function gets the captures and both helpers, and may answer null.
  const P = [];
  const pattern = (en, de, zh) => P.push([en, de, zh]);
  const plural = (n, one, many) => (Number(n) === 1 ? one : many);

  pattern(/^Error: ([\s\S]+)$/, 'Fehler: {~1}', '错误：{~1}');
  pattern(/^Too many failed logins\. Try again in (\d+) s\.$/, 'Zu viele fehlgeschlagene Anmeldungen. Versuche es in {1} s erneut.', '登录失败次数过多，请在 {1} 秒后重试。');
  pattern(/^(\d+) h (\d+) min$/, '{1} h {2} min', '{1} 小时 {2} 分');
  pattern(/^(\d+) min (\d+) s$/, '{1} min {2} s', '{1} 分 {2} 秒');
  pattern(/^(\d+) min$/, '{1} min', '{1} 分钟');
  pattern(/^(\d+) s$/, '{1} s', '{1} 秒');
  pattern(/^today (.+)$/, 'heute {1}', '今天 {1}');
  pattern(/^Default: ([\s\S]+)$/, 'Standard: {~1}', '默认：{~1}');
  pattern(/^Default \((.+)\)$/, 'Standard ({~1})', '默认（{~1}）');
  pattern(/^(.+) \(set by hand\)$/, '{1} (von Hand gesetzt)', '{1}（手动设置）');
  pattern(/^(.+):$/, (m, t) => (dictionary.has(m[1]) ? `${t(m[1])}:` : null), (m, t) => (dictionary.has(m[1]) ? `${t(m[1])}：` : null));
  pattern(/^(.+?) (must .+|is not .+)$/,
    (m, t) => (dictionary.has(m[1]) && validation(m[2]) ? `${t(m[1])} ${validation(m[2])[0]}` : null),
    (m, t) => (dictionary.has(m[1]) && validation(m[2]) ? `${t(m[1])}${validation(m[2])[1]}` : null));

  // Overview.
  pattern(/^ProsperoSunshine (.+) · firmware (.+)$/, 'ProsperoSunshine {1} · Firmware {2}', 'ProsperoSunshine {1} · 固件 {2}');
  pattern(/^running to ([\s\S]+)$/, 'läuft zu {1}', '正在串流到 {1}');
  pattern(/^Copied (.+)$/, '{1} kopiert', '已复制 {1}');
  pattern(/^(.+) is waiting for a PIN\.$/, '{@1} wartet auf eine PIN.', '{@1} 正在等待 PIN。');
  pattern(/^Deny: (.+)$/, 'Ablehnen: {1}', '拒绝：{1}');
  pattern(/^End stream: (.+)$/, 'Stream beenden: {@1}', '结束串流：{@1}');
  pattern(/^(\d+) pads?$/, (m) => `${m[1]} Controller`, '{1} 个控制器');
  pattern(/^sending (\d+) kbps( \(low\))?$/,
    (m) => `sendet ${m[1]} kbps${m[2] ? ' (niedrig)' : ''}`, (m) => `发送 ${m[1]} kbps${m[2] ? '（偏低）' : ''}`);
  pattern(/^(\d+) % of the (\d+) kbps asked for\. A still picture needs less, so a low share there is no fault\.$/,
    '{1} % der angeforderten {2} kbps. Ein Standbild braucht weniger, ein niedriger Anteil ist dort kein Fehler.',
    '达到请求的 {2} kbps 的 {1}%。静止画面所需数据较少，此时比例偏低并非故障。');
  pattern(/^(\d+) ms \(high\)$/, '{1} ms (hoch)', '{1} ms（偏高）');
  pattern(/^Show all (\d+)$/, 'Alle {1} anzeigen', '显示全部 {1} 条');
  pattern(/^(\d+) kbps sent on average$/, 'im Mittel {1} kbps gesendet', '平均发送 {1} kbps');
  pattern(/^peak ping (\d+) ms$/, 'höchster Ping {1} ms', '最高延迟 {1} ms');
  pattern(/^capture interruptions (\d+)$/, 'Aufnahmeabbrüche {1}', '采集中断 {1} 次');
  pattern(/^round trip (\d+) ms$/, 'Laufzeit {1} ms', '往返延迟 {1} ms');
  pattern(/^(\d+) kbps asked$/, '{1} kbps angefordert', '请求 {1} kbps');
  pattern(/^Asked for a new picture (\d+) times?(?:, about ([\d.]+) a minute)?(?:; (\d+) frames? reported lost)?( \(often\))?$/,
    (m) => `${m[1]}× ein neues Bild angefordert${m[2] ? `, etwa ${m[2]} pro Minute` : ''}${m[3] ? `; ${m[3]} ${plural(m[3], 'Frame', 'Frames')} als verloren gemeldet` : ''}${m[4] ? ' (häufig)' : ''}`,
    (m) => `请求新画面 ${m[1]} 次${m[2] ? `，约每分钟 ${m[2]} 次` : ''}${m[3] ? `；报告丢失 ${m[3]} 帧` : ''}${m[4] ? '（频繁）' : ''}`);

  // UPnP, a line built from parts (upnpText).
  pattern(/^([\s\S]*)\. ([^\s]+|Its internet side) is private: a router or your provider in front must forward the ports to ([\s\S]+)$/,
    (m, t) => `${t(m[1])}. ${m[2] === 'Its internet side' ? 'Seine Internetseite' : m[2]} ist privat: Ein vorgeschalteter Router oder dein Anbieter muss die Ports an ${m[3]} weiterleiten`,
    (m, t) => `${t(m[1])}。${m[2] === 'Its internet side' ? '其公网侧' : m[2]} 是内网地址：上级路由器或运营商需将端口转发到 ${m[3]}`);
  pattern(/^([\s\S]+?)\. Router in front: ([\s\S]+)$/, '{~1}. Vorgeschalteter Router: {~2}', '{~1}。上级路由器：{~2}');
  pattern(/^(\d+) of (\d+) ports forwarded by (.+?)(?: \(internet side ([^)]*)\))?(?:; ([\s\S]+))?$/,
    (m, t) => `${m[1]} von ${m[2]} Ports weitergeleitet durch ${m[3]}${m[4] ? ` (Internetseite ${m[4]})` : ''}${m[5] ? `; ${m[5].split('; ').map(t).join('; ')}` : ''}`,
    (m, t) => `${m[3]} 已转发 ${m[2]} 个端口中的 ${m[1]} 个${m[4] ? `（公网地址 ${m[4]}）` : ''}${m[5] ? `；${m[5].split('; ').map(t).join('；')}` : ''}`);
  const ports = (list) => list.replace(' and ', ' und ');
  pattern(/^(TCP|UDP) ([\d, and]+) (?:go|goes) to (.+), another device: turn UPnP off there or change Base port$/,
    (m) => `${m[1]} ${ports(m[2])} ${m[2].includes('and') ? 'gehen' : 'geht'} an ${m[3]}, ein anderes Gerät: Schalte UPnP dort aus oder ändere den Basisport`,
    (m) => `${m[1]} ${m[2].replace(' and ', ' 和 ')} 被转发到另一台设备 ${m[3]}：请在该设备上关闭 UPnP 或更改基础端口`);
  pattern(/^([\s\S]+), the router keeps it for itself: change Base port$/, '{~1}, der Router behält ihn für sich: Ändere den Basisport', '{~1}，路由器保留了该端口：请更改基础端口');

  // The host's numbers behind a health line (stream_health.hpp).
  pattern(/^(The device asked .+? checks\)\.) (The host sent .+)$/, '{~1} {~2}', '{~1}{~2}');
  pattern(/^The device asked for a new picture (\d+) times in the last (\d+) s \(in (\d+) of (\d+) checks\)\.$/,
    'Das Gerät hat in den letzten {2} s {1}× ein neues Bild angefordert (bei {3} von {4} Prüfungen).', '过去 {2} 秒内设备请求新画面 {1} 次（{4} 次检查中有 {3} 次）。');
  pattern(/^The host sent (\d+) kbit\/s on average over the last (\d+) s; the stream asked for (\d+) kbit\/s\.$/,
    'Der Host hat in den letzten {2} s im Mittel {1} kbit/s gesendet; der Stream hat {3} kbit/s angefordert.', '过去 {2} 秒内主机端平均发送 {1} kbit/s；串流请求的是 {3} kbit/s。');
  // "<name>: <health line>", as announced.
  pattern(/^(.+?): (Video sending has stopped[\s\S]+|Many lost frames: [\s\S]+|The host sends far more video [\s\S]+)$/, '{1}: {~2}', '{1}：{~2}');

  // Players.
  pattern(/^(.+)'s controller$/, 'Controller von {@1}', '{@1} 的控制器');
  pattern(/^(.+) was taken from it or signed out on the console$/, '{@1} wurde ihm weggenommen oder auf der Konsole abgemeldet', '{@1} 已被取走或已在主机上注销');
  const also = (name, de, zh) => (name ? (de ? ` ${de}` : zh) : '');
  const blocks = '(?: While it is on the console, a game may ignore a controller at the console that plays as (.+?)\\.)?';
  const ignoreDe = (n) => `Solange er an der Konsole ist, ignoriert ein Spiel womöglich einen Controller an der Konsole, der als ${n} spielt.`;
  const ignoreZh = (n) => `在其接入主机期间，游戏可能会忽略主机旁使用 ${n} 的控制器。`;
  pattern(new RegExp(`^(.+?) is still on the console(?: as (.+?))?, although (.+?) no longer streams\\.${blocks}$`),
    (m, t, n) => `${t(m[1])} ist noch an der Konsole${m[2] ? ` als ${n(m[2])}` : ''}, obwohl ${m[3] === 'its device' ? 'sein Gerät' : n(m[3])} nicht mehr streamt.${also(m[4], m[4] && ignoreDe(n(m[4])))}`,
    (m, t, n) => `${m[3] === 'its device' ? '其设备' : n(m[3])}已停止串流，但${t(m[1])}仍接在主机上${m[2] ? `（用户：${n(m[2])}）` : ''}。${also(m[4], '', m[4] && ignoreZh(n(m[4])))}`);
  pattern(new RegExp(`^(.+?) plays as (.+?) and has had no input for (.+?)\\.${blocks}$`),
    (m, t, n) => `${t(m[1])} spielt als ${n(m[2])} und hatte seit ${t(m[3])} keine Eingabe.${also(m[4], m[4] && ignoreDe(n(m[4])))}`,
    (m, t, n) => `${t(m[1])}正以 ${n(m[2])} 游玩，已 ${t(m[3])}无输入。${also(m[4], '', m[4] && ignoreZh(n(m[4])))}`);
  pattern(/^(.+?) reaches no one: (.+?)\. Release the controller, and its next button press joins again\.$/,
    '{~1} erreicht niemanden: {~2}. Entferne den Controller; beim nächsten Tastendruck ist er wieder dabei.', '{~1}的输入无处可达：{~2}。释放该控制器后，下次按键会重新接入。');
  pattern(/^A controller reaches no one: (.+)\.$/, 'Ein Controller erreicht niemanden: {~1}.', '有一个控制器的输入无处可达：{~1}。');
  const list = (value, n) => value.split(', ').map(n).join(', ');
  pattern(/^Input waits: no game in front, and (.+) can't use the console's menus\.$/,
    (m, t, n) => `Eingabe wartet: Kein Spiel im Vordergrund, und ${list(m[1], n)} darf die Konsolenmenüs nicht bedienen.`,
    (m, t, n) => `输入等待中：当前没有游戏在前台，且 ${list(m[1], n)} 无权操作主机菜单。`);
  pattern(/^Input waits until a game is in front\. It plays (.+)'s controller\.$/, 'Eingabe wartet, bis ein Spiel im Vordergrund ist. Es spielt mit dem Controller von {@1}.', '输入将等到有游戏在前台。它使用的是 {@1} 的控制器。');
  pattern(/^its controller is passed to (.+), who plays as (.+)\. Tap Up\+Square to take it back\.$/, 'sein Controller ist an {@1} weitergegeben, gespielt wird als {@2}. Oben+Quadrat antippen, um ihn zurückzuholen.', '其控制器已转交给 {@1}，对方以 {@2} 游玩。轻按上+□ 收回。');
  pattern(/^its controller is on the console, but (.+), and its input reaches no one\.$/, 'sein Controller ist an der Konsole, aber {~1}, und seine Eingaben erreichen niemanden.', '其控制器已接入主机，但{~1}，其输入无处可达。');
  pattern(/^The console moved a controller from (.+) to (.+)\.$/, 'Die Konsole hat einen Controller von {@1} zu {@2} verschoben.', '主机将一个控制器从 {@1} 移到了 {@2}。');
  pattern(/^the console moved it here from (.+)$/, 'die Konsole hat ihn von {@1} hierher verschoben', '主机将其从 {@1} 移到此处');
  pattern(/^passed to (.+), who plays on it$/, 'an {@1} weitergegeben, wird damit gespielt', '已转交给 {@1}，由对方使用');
  pattern(/^passed by (.+)$/, 'weitergegeben von {@1}', '由 {@1} 转交');
  pattern(/^(.+): show its stream$/, '{@1}: seinen Stream anzeigen', '{@1}：查看其串流');
  pattern(/^idle (.+?)( \(long\))?$/, (m, t) => `inaktiv ${t(m[1])}${m[2] ? ' (lange)' : ''}`, (m, t) => `空闲 ${t(m[1])}${m[2] ? '（较久）' : ''}`);
  pattern(/^signs out in (\d+) s$/, 'Abmeldung in {1} s', '{1} 秒后注销');
  pattern(/^(\d+) controllers at the console$/, '{1} Controller an der Konsole', '主机旁有 {1} 个控制器');
  pattern(/^Not signed in \((\d+)\):$/, 'Nicht angemeldet ({1}):', '未登录（{1}）：');
  pattern(/^(.+) asks for (.+)'s controller\.$/, '{@1} bittet um den Controller von {@2}.', '{@1} 请求使用 {@2} 的控制器。');
  pattern(/^asks for (.+)'s controller\.$/, 'bittet um den Controller von {@1}.', '请求使用 {@1} 的控制器。');
  pattern(/^(\d+) s left to answer\.$/, 'Noch {1} s zum Antworten.', '剩余 {1} 秒可回应。');
  pattern(/^plays for (.+)\.$/, 'spielt für {@1}.', '正在代 {@1} 游玩。');
  pattern(/^Pass the controller to: (.+)$/, 'Controller weitergeben an: {@1}', '将控制器转交给：{@1}');
  pattern(/^Decline the request of: (.+)$/, 'Anfrage ablehnen von: {@1}', '拒绝请求：{@1}');
  pattern(/^Take the controller back from: (.+)$/, 'Controller zurückholen von: {@1}', '收回控制器：{@1}');
  pattern(/^Release controller: (.+)$/, 'Controller entfernen: {@1}', '释放控制器：{@1}');
  pattern(/^(\d+) playing$/, '{1} spielen', '{1} 个游玩中');
  pattern(/^(\d+) watching$/, '{1} schauen zu', '{1} 个观看中');
  pattern(/^(\d+) input held back$/, '{1} mit angehaltener Eingabe', '{1} 个输入暂缓');
  pattern(/^(\d+) streams?$/, (m) => `${m[1]} ${plural(m[1], 'Stream', 'Streams')}`, '{1} 个串流');
  pattern(/^(\d+) problems? with controllers$/, (m) => `${m[1]} ${plural(m[1], 'Problem', 'Probleme')} mit Controllern`, '{1} 个控制器问题');
  pattern(/^(.+) in front on the console$/, '{@1} auf der Konsole im Vordergrund', '主机当前用户：{@1}');
  pattern(/^(\d+)×(\d+) at (\d+) fps$/, '{1}×{2} mit {3} fps', '{1}×{2}，{3} fps');
  pattern(/^since (.+) \((.+)\)$/, 'seit {1} ({~2})', '自 {1} 起（{~2}）');
  pattern(/^ping (\d+) ms$/, 'Ping {1} ms', '延迟 {1} ms');
  pattern(/^min (\d+)$/, 'min. {1}', '最小 {1}');
  pattern(/^avg (\d+)$/, 'Ø {1}', '平均 {1}');
  pattern(/^max (\d+) ms$/, 'max. {1} ms', '最大 {1} ms');
  pattern(/^last (\d.*)$/, 'letzte {~1}', '最近 {~1}');
  pattern(/^asked for a new picture (\d+) times?$/, '{1}× neues Bild angefordert', '请求新画面 {1} 次');
  pattern(/^Ping over the last (.+?): (.+?); (.+?)(?: \(in (\d+) of (\d+) readings\))?\.$/,
    (m, t) => `Ping (${t(m[1])}): ${t(m[2])}; ${t(m[3])}${m[4] ? ` (in ${m[4]} von ${m[5]} Messwerten)` : ''}.`,
    (m, t) => `最近 ${t(m[1])}的延迟：${t(m[2])}；${t(m[3])}${m[4] ? `（${m[5]} 次读数中有 ${m[4]} 次）` : ''}。`);
  pattern(/^Take (.+)'s controller off the console\? Its stream goes on, and the controller comes back at its next button press\.$/,
    'Controller von {@1} von der Konsole entfernen? Der Stream läuft weiter, und der Controller kommt beim nächsten Tastendruck zurück.', '要从主机上移除 {@1} 的控制器吗？串流继续，下次按键时控制器重新接入。');
  pattern(/^The console didn't remove (\d+) of (.+)'s controllers: still on the console\. Try again\.$/,
    'Die Konsole hat {1} Controller von {@2} nicht entfernt: noch an der Konsole. Versuche es erneut.', '主机未能移除 {@2} 的 {1} 个控制器，它们仍在主机上。请重试。');
  pattern(/^(.+)'s controller is off the console\. It comes back at its next button press\.$/,
    'Der Controller von {@1} ist von der Konsole entfernt. Er kommt beim nächsten Tastendruck zurück.', '{@1} 的控制器已从主机移除，下次按键时重新接入。');
  pattern(/^(.+) has the controller now\.$/, '{@1} hat jetzt den Controller.', '控制器现在由 {@1} 使用。');
  pattern(/^(.+)'s request was declined\.$/, 'Die Anfrage von {@1} wurde abgelehnt.', '已拒绝 {@1} 的请求。');
  pattern(/^The controller is back from (.+)\.$/, 'Der Controller ist von {@1} zurück.', '已从 {@1} 收回控制器。');

  // Devices and dialogs.
  pattern(/^last mode (.+)$/, 'letzter Modus {1}', '上次模式 {1}');
  pattern(/^Profiles: (.+)$/,
    (m, t, n) => `Profile: ${dictionary.has(m[1]) ? t(m[1]) : m[1].split(', ').map((p) => menuName(p, n, ' (Menüs)')).join(', ')}`,
    (m, t, n) => `用户：${dictionary.has(m[1]) ? t(m[1]) : m[1].split(', ').map((p) => menuName(p, n, '（菜单）')).join('、')}`);
  const menuName = (value, n, suffix) => (value.endsWith(' (menus)') ? n(value.slice(0, -8)) + suffix : n(value));
  pattern(/^profile (.+) \(no longer on the console\)$/, 'Profil {1} (nicht mehr auf der Konsole)', '用户 {1}（主机上已不存在）');
  pattern(/^profile (\S+)$/, 'Profil {1}', '用户 {1}');
  pattern(/^Profiles of (.+)$/, 'Profile von {@1}', '{@1} 的用户');
  pattern(/^(.+) is paired$/, '{@1} ist gekoppelt', '{@1} 已配对');
  pattern(/^Rename: (.+)$/, 'Umbenennen: {1}', '重命名：{1}');
  pattern(/^Unpair: (.+)$/, 'Entkoppeln: {1}', '取消配对：{1}');
  pattern(/^You trust this device: it also sees the apps hidden in Apps\. ([\s\S]+)$/, 'Du vertraust diesem Gerät: Es sieht auch die unter Apps verborgenen Apps. {~1}', '你信任此设备：它也能看到在“应用”中隐藏的应用。{~1}');
  pattern(/^([\s\S]+) Choose its profiles to limit it, or trust it if it's yours\.$/, '{~1} Wähle seine Profile, um es einzuschränken, oder vertraue ihm, wenn es deins ist.', '{~1}可通过指定用户来限制它；如果是你自己的设备，也可设为信任。');
  pattern(/^Its first controller plays as (.+)\. A further controller doesn't join\.$/, 'Sein erster Controller spielt als {@1}. Ein weiterer spielt nicht mit.', '其第一个控制器使用 {@1}，更多控制器不会加入。');
  pattern(/^Moonlight shows a PS5 Screen for each of (.+): the first controller plays as the one picked, and each further one as the next of them that is free \(or where it last switched to\)\. A controller beyond them doesn't join\.$/,
    'Moonlight zeigt je einen „PS5 Screen“ für {1}: Der erste Controller spielt als das gewählte, jeder weitere als das nächste freie davon (oder dort, wohin er zuletzt gewechselt hat). Darüber hinaus spielt kein Controller mit.', 'Moonlight 为 {1} 各显示一个“PS5 Screen”：第一个控制器使用所选用户，其余依次使用下一个空闲用户（或上次切换到的用户）。超出数量的控制器不会加入。');
  pattern(/^PS, Create and "PS5 Screen" for (.+)\. Every other profile only plays games\.$/, 'PS, Create und „PS5 Screen“ für {1}. Jedes andere Profil spielt nur.', '{1} 可使用 PS、Create 和“PS5 Screen”。其他用户只能玩游戏。');
  pattern(/^Only (.+) reach the console's menus from a device with profiles of its own\. Every other profile plays games only\.$/, 'Von Geräten mit eigenen Profilen erreicht nur {1} die Konsolenmenüs. Jedes andere Profil spielt nur.', '在指定了用户的设备上，只有 {1} 能操作主机菜单。其他用户只能玩游戏。');
  pattern(/^The profiles were saved, but the device couldn't be marked trusted: ([\s\S]+)$/, 'Die Profile wurden gespeichert, aber das Gerät konnte nicht als vertrauenswürdig markiert werden: {~1}', '用户设置已保存，但无法将设备设为受信任：{~1}');
  pattern(/^End the stream to (.+)\? The game and other streams go on\.$/, 'Den Stream zu {@1} beenden? Das Spiel und andere Streams laufen weiter.', '要结束到 {@1} 的串流吗？游戏和其他串流继续。');
  pattern(/^Also unpair (.+), so it can't connect again without a new PIN\?$/, '{@1} auch entkoppeln, sodass es sich ohne neue PIN nicht wieder verbinden kann?', '同时取消与 {@1} 的配对吗？之后需要新的 PIN 才能再次连接。');
  pattern(/^OK: end and unpair\. Cancel: only end the stream\.$/, 'OK: beenden und entkoppeln. Abbrechen: nur den Stream beenden.', '确定：结束并取消配对。取消：仅结束串流。');
  pattern(/^Deny the pairing request from (.+)\?$/, 'Kopplungsanfrage von {1} ablehnen?', '要拒绝来自 {1} 的配对请求吗？');
  pattern(/^Unpair (.+)\? A running stream of it ends, and it has to pair again with a PIN to stream\.$/, '{1} entkoppeln? Ein laufender Stream endet, und zum Streamen muss es sich erneut mit einer PIN koppeln.', '要取消与 {1} 的配对吗？其正在进行的串流将结束，再次串流需用 PIN 重新配对。');
  pattern(/^Trust (.+)\? It (will play|keeps playing) as any profile on the console, yours included\. Devices shows it as Trusted, the risky setup notice leaves it out, and it sees the apps hidden in Apps\.$/,
    (m) => `${m[1]} vertrauen? Es ${m[2] === 'will play' ? 'wird' : 'kann weiterhin'} als jedes Profil der Konsole spielen, auch als deines. Unter Geräte erscheint es als vertrauenswürdig, der Risikohinweis lässt es aus, und es sieht die unter Apps verborgenen Apps.`,
    (m) => `要信任 ${m[1]} 吗？它${m[2] === 'will play' ? '将可以' : '将继续'}以主机上的任意用户游玩，包括你的。“设备”中会显示为受信任，风险提示不再包含它，它也能看到在“应用”中隐藏的应用。`);
  pattern(/^(.+) is trusted\.$/, '{@1} wird jetzt vertraut.', '{@1} 已设为受信任。');
  pattern(/^(.+) is no longer trusted\.$/, '{@1} wird nicht mehr vertraut.', '已取消对 {@1} 的信任。');
  pattern(/^(.+) follows the output's size\.$/, '{@1} folgt der Ausgabegröße.', '{@1} 将跟随输出分辨率。');
  pattern(/^(.+) keeps its size: its stream ends when the console takes the size away\.$/, '{@1} behält seine Größe: Der Stream endet, wenn die Konsole sie nicht mehr zulässt.', '{@1} 保持原分辨率：当主机无法提供该分辨率时串流结束。');
  const riskyOne = /^Risky setup: (.+) can play as any profile on this console, with its games and saves\.$/;
  pattern(/^Risky setup: (\d+) paired devices can play as any profile on this console, with its games and saves \((.+)\)\.$/,
    'Riskante Einrichtung: {1} gekoppelte Geräte können als jedes Profil dieser Konsole spielen, mit dessen Spielen und Spielständen ({2}).', '风险配置：{1} 台已配对设备可以使用此主机上的任意用户及其游戏和存档（{2}）。');
  pattern(riskyOne, 'Riskante Einrichtung: {1} kann als jedes Profil dieser Konsole spielen, mit dessen Spielen und Spielständen.', '风险配置：{1} 可以使用此主机上的任意用户及其游戏和存档。');
  pattern(/^(\d+) devices can play as any profile on this console \((.+)\)\. Choose their profiles to limit them, or tap a badge to trust that device\.$/,
    '{1} Geräte können als jedes Profil dieser Konsole spielen ({2}). Wähle ihre Profile, um sie einzuschränken, oder tippe auf ein Schildchen, um dem Gerät zu vertrauen.', '{1} 台设备可以使用此主机上的任意用户（{2}）。可指定用户来限制它们，或点击标签信任该设备。');
  pattern(/^(.+) can play as any profile on this console\. Choose its profiles to limit it, or tap its badge to trust it\.$/,
    '{1} kann als jedes Profil dieser Konsole spielen. Wähle seine Profile, um es einzuschränken, oder tippe auf sein Schildchen, um ihm zu vertrauen.', '{1} 可以使用此主机上的任意用户。可指定用户来限制它，或点击其标签设为信任。');
  pattern(/^Stop warning about (this device|these (\d+) devices) here\? They can still play as any profile on the console, with its games and saves, and Devices still marks them Risky\. A device that becomes risky later is warned about again\.$/,
    (m) => `Hier nicht mehr vor ${m[2] ? `diesen ${m[2]} Geräten` : 'diesem Gerät'} warnen? Als jedes Profil der Konsole spielen, mit dessen Spielen und Spielständen, geht weiterhin, und unter Geräte bleibt die Markierung „Riskant“. Wird später ein Gerät riskant, wird wieder gewarnt.`,
    (m) => `不再在此提示${m[2] ? `这 ${m[2]} 台设备` : '此设备'}吗？它们仍可使用主机上的任意用户及其游戏和存档，“设备”中仍标记为有风险。之后出现新的风险设备时会再次提示。`);

  // Apps and keyboard.
  pattern(/^Show to all: (.+)$/, 'Allen zeigen: {1}', '对所有设备显示：{1}');
  pattern(/^Hide: (.+)$/, 'Verbergen: {1}', '隐藏：{1}');
  pattern(/^(\S+), not installed any more$/, '{1}, nicht mehr installiert', '{1}，已卸载');
  pattern(/^Default profile: (.+)\. Keys by game: (on|off)\. Both are in$/,
    (m, t) => `Standardprofil: ${t(m[1])}. Tasten je Spiel: ${m[2] === 'on' ? 'an' : 'aus'}. Beides steht unter`,
    (m, t) => `默认方案：${t(m[1])}。按游戏选键位：${m[2] === 'on' ? '开' : '关'}。两项均位于`);
  pattern(/^keyboard_profiles\.txt has (\d+) lines? the host can't read; sunshine\.log names (?:it|them)\.$/,
    (m) => `keyboard_profiles.txt hat ${m[1]} ${plural(m[1], 'Zeile', 'Zeilen')}, die der Host nicht lesen kann; sunshine.log nennt sie.`,
    'keyboard_profiles.txt 中有 {1} 行主机端无法读取；详见 sunshine.log。');
  pattern(/^Keyboard profile for (.+)$/, 'Tastaturprofil für {1}', '{1} 的键位方案');
  pattern(/^Automatic: (.+) \((chosen here|title map|default profile)\)$/, 'Automatisch: {~1} ({~2})', '自动：{~1}（{~2}）');
  pattern(/^(.+) \(your own\)$/, '{1} (eigenes)', '{1}（自定义）');
  pattern(/^(.+) plays with (.+) on a keyboard\.$/,
    (m, t) => (m[2] === 'its automatic profile' ? `${m[1]} spielt auf der Tastatur mit seinem automatischen Profil.` : `${m[1]} spielt auf der Tastatur mit ${t(m[2])}.`),
    (m, t) => (m[2] === 'its automatic profile' ? `${m[1]} 使用键盘时采用自动方案。` : `${m[1]} 使用键盘时采用“${t(m[2])}”方案。`));
  pattern(/^(.+) is hidden from devices that aren't trusted\.$/, '{1} ist vor nicht vertrauenswürdigen Geräten verborgen.', '{1} 已对不受信任的设备隐藏。');
  pattern(/^Every device sees (.+) again\.$/, 'Alle Geräte sehen {1} wieder.', '所有设备将重新看到 {1}。');

  // Settings and logs.
  const validations = [
    [/^must be between (-?\d+) and (-?\d+)$/, 'muss zwischen $1 und $2 liegen', '必须在 $1 到 $2 之间'],
    [/^must not be empty or start or end with a space$/, 'darf nicht leer sein und nicht mit einem Leerzeichen beginnen oder enden', '不能为空，也不能以空格开头或结尾'],
    [/^must be at most 63 characters$/, 'darf höchstens 63 Zeichen lang sein', '最多 63 个字符'],
    [/^must not contain # or \[$/, 'darf weder # noch [ enthalten', '不能包含 # 或 ['],
    [/^is not one of the offered values$/, 'ist keiner der angebotenen Werte', '不是可选值之一'],
    [/^is not a number$/, 'ist keine Zahl', '不是数字'],
    [/^must be 0 or 1$/, 'muss 0 oder 1 sein', '必须为 0 或 1'],
  ];
  function validation(text) {
    const found = validations.find(([en]) => en.test(text));
    return found ? [text.replace(found[0], found[1]), text.replace(found[0], found[2])] : null;
  }
  pattern(/^(.+) could not be written$/, '{1} konnte nicht geschrieben werden', '无法写入 {1}');
  pattern(/^(.+) is not a setting of the web page$/, '{1} ist keine Einstellung der Webseite', '{1} 不是网页设置项');
  pattern(/^(.+) is not text$/, '{1} ist kein Text', '{1} 不是文本');
  pattern(/^For what is untested on (.+?)\. Off by default; what fails turns itself off\.$/,
    (m) => `Für das, was auf ${place(m[1], 'dieser Firmware')} ungetestet ist. Standardmäßig aus; was fehlschlägt, schaltet sich selbst ab.`,
    (m) => `用于在${place(m[1], '此固件')}上未经测试的功能。默认关闭；运行失败的功能会自动关闭。`);
  pattern(/^Nothing to switch on (.+?): all of this is verified there\.$/,
    (m) => `Auf ${place(m[1], 'dieser Firmware')} gibt es nichts zu schalten: Alles davon ist dort geprüft.`,
    (m) => `在${place(m[1], '此固件')}上无需任何开关：这些功能均已验证。`);
  pattern(/^Verified on (.+?): it is there without a switch, and this switch changes nothing\.$/,
    (m) => `Auf ${place(m[1], 'dieser Firmware')} geprüft: Es ist auch ohne Schalter da, und dieser Schalter ändert nichts.`,
    (m) => `已在${place(m[1], '此固件')}上验证：无需开关即可使用，此开关不起作用。`);
  const place = (value, unknown) => (value === 'this firmware' ? unknown : value);
  pattern(/^(\d+) of (\d+) lines shown$/, '{1} von {2} Zeilen angezeigt', '显示 {2} 行中的 {1} 行');
  pattern(/^(\d+) lines$/, '{1} Zeilen', '{1} 行');
  pattern(/^\(empty\)$/, '(leer)', '（空）');
  pattern(/^\(no line matches\)$/, '(keine passende Zeile)', '（没有匹配的行）');

  // What may stand where a name is missing: the only texts translated in a place that holds names.
  const STAND_INS = new Set(['A device', "A device the host doesn't know", 'Unknown device', 'The new device', 'this device',
    'its profile', 'PS5 home or system menu', 'Foreground unavailable']);
  const isStandIn = (text) => STAND_INS.has(text) || /^profile [^ ]+( \(no longer on the console\))?$/.test(text);

  function fill(template, match, i) {
    return template.replace(/\{([~@]?)(\d)\}/g, (all, kind, index) => {
      const value = match[Number(index)] ?? '';
      if (kind === '~') return inner(value, i) ?? value;
      if (kind === '@') return isStandIn(value) ? inner(value, i) ?? value : value;
      return value;
    });
  }

  // The translation of one trimmed text, or null. i: 0 German, 1 Chinese.
  function inner(text, i) {
    const exact = dictionary.get(text);
    if (exact) return exact[i];
    const t = (value) => inner(value, i) ?? value;
    const n = (value) => (isStandIn(value) ? t(value) : value);
    for (const entry of P) {
      const match = entry[0].exec(text);
      if (!match) continue;
      const result = entry[i + 1];
      const out = typeof result === 'function' ? result(match, t, n) : fill(result, match, i);
      if (out !== null) return out;
    }
    // Facts joined by middle dots ("2 playing · 1 watching") are translated one by one.
    if (text.includes('·')) {
      const parts = text.split(/(\s*·\s*)/);
      let changed = false;
      for (let k = 0; k < parts.length; k += 2) {
        const out = parts[k] ? inner(parts[k], i) : null;
        if (out !== null) { changed = changed || out !== parts[k]; parts[k] = out; }
      }
      if (changed) return parts.join('');
    }
    return null;
  }

  // `source` in `language`, with its leading and trailing space kept; `source` itself where there is no translation.
  function translate(source, language) {
    const i = LANGUAGES.indexOf(language) - 1;
    if (i < 0 || source.length > LONGEST) return source;
    const [, before, body, after] = /^(\s*)([\s\S]*?)(\s*)$/.exec(source);
    if (!body) return source;
    const out = inner(body.replace(/\s+/g, ' '), i);
    return out === null ? source : before + out + after;
  }

  // Line by line: a confirm() question has paragraphs of its own.
  const paragraphs = (text, language) => String(text).split(/(\n+)/).map((part, k) => (k % 2 ? part : translate(part, language))).join('');

  // The first of the browser's languages the page has. Traditional Chinese is not Simplified, so it doesn't match.
  function preferred(languages) {
    for (const tag of languages || []) {
      const [base, ...rest] = String(tag).toLowerCase().split(/[-_]/);
      if (base === 'en' || base === 'de') return base;
      if (base === 'zh' && !rest.includes('hant') && (rest.includes('hans') || !rest.some((r) => ['tw', 'hk', 'mo'].includes(r)))) return 'zh-CN';
    }
    return 'en';
  }

  function stored() {
    try {
      const value = window.localStorage.getItem(STORE);
      return LANGUAGES.includes(value) ? value : null;
    } catch { return null; }
  }

  let choice = stored() || 'auto';
  let language = 'en';
  const resolve = () => (choice !== 'auto' ? choice
    : preferred(navigator.languages && navigator.languages.length ? navigator.languages : [navigator.language]));

  // What tr() handed out, back to its English, so that text made with it follows a change of language too.
  const produced = new Map();
  function tr(english) {
    const out = paragraphs(english, language);
    if (out !== english) {
      if (produced.size > 500) produced.clear();
      produced.set(out, english);
    }
    return out;
  }
  window.tr = tr;

  // Which texts may be translated under an element: 'all', 'none' (names, the log, what another script words itself),
  // 'names' (a place for a name: only the page's own stand-ins) or 'devices-link' (names, and the word "Devices").
  function textRule(element) {
    for (let node = element; node && node.nodeType === 1; node = node.parentElement) {
      const tag = node.tagName.toUpperCase(), parent = node.parentElement;
      const has = (name) => !!node.classList && node.classList.contains(name);
      if (['SCRIPT', 'STYLE', 'PRE', 'TEXTAREA'].includes(tag)) return 'none';
      if (['log', 'host-name', 'monitor-title', 'pad-readings'].includes(node.id)) return 'none';
      // An option without a value attribute sends its text: translating it would change what is chosen.
      if (tag === 'OPTION' && !node.hasAttribute('value')) return 'none';
      if (node.id === 'pin-target' && element.getAttribute('value')) return 'none';
      if (node.id === 'language') return element.getAttribute('value') === 'auto' ? 'all' : 'none';
      if (tag === 'STRONG' && parent && parent.classList.contains('live-panel')) return 'none';
      if (has('title') && !within(node, 'settings')) return 'names';
      if (has('who') || has('chip') || has('avatar')) return 'names';
      if ((tag === 'STRONG' || has('link')) && parent && parent.classList.contains('holder') && !parent.classList.contains('quiet')) return 'names';
      if (tag === 'STRONG' && (within(node, null, 'pass') || (parent && parent.classList.contains('players-screen')))) return 'names';
      // The trusted devices' names, and the link to Devices between them.
      if (tag === 'BUTTON' && within(node, 'apps-trusted')) return 'devices-link';
      if (tag === 'SPAN' && parent && parent.tagName.toUpperCase() === 'LABEL' && !parent.classList.contains('later')
          && (within(node, 'profiles-list') || within(node, 'menus-list'))) return 'names';
      // The overview's "App" row holds a game's name.
      if (tag === 'DD' && within(node, 'status')) {
        const term = node.previousElementSibling;
        const text = term && term.firstChild;
        if (text && (texts.get(text)?.source ?? text.data) === 'App') return 'names';
      }
    }
    return 'all';
  }

  function within(node, id, className) {
    for (let up = node.parentElement; up; up = up.parentElement) {
      if ((id && up.id === id) || (className && up.classList.contains(className))) return true;
    }
    return false;
  }

  const texts = new WeakMap();       // text node -> { source, out }
  const attributes = new WeakMap();  // element -> { name: { source, out } }
  const ATTRIBUTES = ['aria-label', 'title', 'placeholder'];

  // What a place shows now against what was last written there: unchanged means its English is the recorded one,
  // anything else was written by the page since.
  function next(current, record, allowed) {
    const source = record && current === record.out ? record.source : produced.get(current) ?? current;
    return { source, out: allowed(source) ? translate(source, language) : source };
  }

  function localizeText(node) {
    const parent = node.parentElement;
    if (!parent || !node.data || !/\S/.test(node.data)) return;
    const record = texts.get(node);
    if (!record && node.data.length > LONGEST) return;
    const rule = textRule(parent);
    if (rule === 'none') return;
    const entry = next(node.data, record, (source) => rule === 'all' || isStandIn(source.trim())
      || (rule === 'devices-link' && source === 'Devices'));
    texts.set(node, entry);
    if (node.data !== entry.out) node.data = entry.out;
  }

  function localizeAttribute(element, name) {
    if (!element.hasAttribute(name)) return;
    let records = attributes.get(element);
    if (!records) attributes.set(element, (records = {}));
    const current = element.getAttribute(name);
    records[name] = next(current, records[name], () => true);
    if (current !== records[name].out) element.setAttribute(name, records[name].out);
  }

  function localize(node) {
    if (node.nodeType === 3) { localizeText(node); return; }
    if (node.nodeType !== 1) return;
    for (const name of ATTRIBUTES) localizeAttribute(node, name);
    if (node.id === 'log') return;
    for (const child of node.childNodes) localize(child);
  }

  function select() {
    const box = document.getElementById('language');
    if (box && box.value !== choice) box.value = choice;
  }

  // 'en', 'de', 'zh-CN' or 'auto' (the browser's), remembered in this browser.
  function setLanguage(value) {
    choice = LANGUAGES.includes(value) ? value : 'auto';
    try {
      if (choice === 'auto') window.localStorage.removeItem(STORE);
      else window.localStorage.setItem(STORE, choice);
    } catch { /* kept for this visit only */ }
    apply();
  }

  function apply() {
    language = resolve();
    document.documentElement.lang = language;
    select();
    if (document.body) localize(document.body);
    if (typeof window.dispatchEvent === 'function' && typeof window.CustomEvent === 'function') {
      window.dispatchEvent(new window.CustomEvent('prospero:language', { detail: language }));
    }
  }

  function start() {
    new window.MutationObserver((mutations) => {
      for (const m of mutations) {
        if (m.type === 'childList') for (const node of m.addedNodes) { if (node.isConnected !== false) localize(node); }
        else if (m.type === 'characterData') localizeText(m.target);
        else localizeAttribute(m.target, m.attributeName);
      }
    }).observe(document.body, { subtree: true, childList: true, characterData: true, attributes: true, attributeFilter: ATTRIBUTES });
    // The questions of confirm() and prompt(); prompt's second argument is a device's name and stays as it is.
    for (const name of ['confirm', 'prompt']) {
      const native = window[name];
      if (typeof native === 'function') window[name] = (message, ...rest) => native.call(window, paragraphs(message, language), ...rest);
    }
    document.addEventListener('change', (event) => { if (event.target && event.target.id === 'language') setLanguage(event.target.value); });
    window.addEventListener('languagechange', () => { if (choice === 'auto') apply(); });
    apply();
  }

  window.prosperoI18n = { setLanguage, translate, preferred, strings: STRINGS, get language() { return language; } };

  if (document.body) start();
  else document.addEventListener('DOMContentLoaded', start);
})();
