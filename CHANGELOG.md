#### 1.4.23

* Stop the routing-rules window from opening shorter than its own text **1**

**1**:
The window sizes itself from its layout, and three of its labels wrap. A wrapped label reports its height for a width the layout has not settled on yet, so the window arrived shorter than the text inside it: the opening paragraph lost its last line and the format note below the second box was cut off by the bottom edge. Nothing was wrong with the rules or with saving them, but a window that opens with its own explanation sliced in half reads as a broken program. It now opens at a size its content fits in, and is still free to be resized.

#### 1.4.22

* Let a rule address an outbound inside the provider's own config **1**
* Stop losing a rule's newest field whenever the routing profile is copied **2**
* Keep the per-app choice where a preset or a subscription cannot wipe it **3**
* Tell a process by its full path as well as by its name **4**
* Let a routing selector locked by the provider be unlocked by hand **5**
* Stop a ready-made config's own catch-all rule from quietly never matching **6**
* Keep a hidden subscription's keys hidden once its profile stops **7**
* Offer the machine's applications and the config's own outbounds while a rule is written **8**
* Put the choice of interface in the settings instead of the hidden menu **9**
* Measure the speed of the live connection from the simple interface **10**
* Write your own routing rules without leaving the simple interface **11**

**1**:
Rules only ever reached the outer layer, the client's own routing in sing-box, which decides tunnel or not. Inside a ready-made Xray config the provider's outbounds stayed unreachable: no rule could say "this domain through their direct" or "that one through their block", which is the literal complaint about adding rules on top of a JSON config. A rule can now carry the tag of an outbound that lives inside that config. It is translated into the Xray schema and placed at the head of the provider's own rules, since ours have to come first or his general ones swallow them, and his rules are left exactly as they were, in content and in order. The translation refuses more than it accepts on purpose: a field with no equivalent refuses the whole rule rather than being quietly dropped, because losing one condition widens a rule, and a person who wrote "this domain from this port" would get "this domain". Process names have no equivalent at all, Xray does not know them, and rule sets reach inside only where geoip.dat and geosite.dat are installed, which by default they are not. Whatever cannot be translated is named in the log with its reason, and the editor warns about both traps while the rule is being written. The same rule is kept out of the outer layer, where its tag does not exist and would stop the core from starting, and that holds for the two collectors that mirror domains into DNS routing as well: a domain handled inside the provider's config exits on his side, so resolving it with our direct DNS would leak the query and return an address the exit never meant.

**2**:
RouteRule had a copy constructor written by hand, field by field, and the outer layer builds its rules from a copy of the routing profile. Every field added since someone last updated that constructor was silently dropped in the copy. One had already been lost that way, and the inner outbound tag was about to join it, which would have leaked an inner rule into the outer config and stopped the core from starting. The constructor is gone and the compiler writes it now, which ends the whole class of bug rather than this one instance of it.

**3**:
The per-app choice was stored as rules inside the routing profile that happened to be selected, and that profile is not a durable place. Picking a preset rebuilds it from a template, a subscription rewrites it as often as once an hour, and either one took the list of applications with it, so a person set up their games and their bank and found the choice gone a day later. The choice now lives in the settings, next to the two lists a provider can already send, read by the same parser and placed into the config right after his, so he keeps the first word and his torrent bypass is not overridden by ours. It no longer depends on which routing profile is selected at all, which is the other half of the complaint, and the window says so. Whatever was already set up is moved across once, on the first start of this version, so nobody opens an empty window. Both surfaces move together because they were never apart: the application window wrote through the same per-profile rules that the simple-rules box of the advanced editor shows, so there is no way to tell one from the other. Process lines typed into that box after the move stay in the profile and keep working from there, since the outer layer collects the profile's rules and the settings lists alike.

**4**:
A name is portable and survives the program moving, a full path tells two svchost.exe apart and does not survive it, and only the name was ever written. Each row of the application window now says which of the two identifies it, and a path already set in the rule editor keeps its own row instead of being quietly replaced by a name that would catch every program called that. Names and paths go out as separate rules, because inside one rule the core requires every field to match at once and a rule carrying both matched nothing. Paths are brought to the form the platform itself uses when the config is built rather than trusted as they arrive, since Windows knows a process by its backslashes and the path may come from the window or from the editor.

**5**:
A subscription that asks the client to hide its settings had the routing selector greyed out along with them, and the complaint that the client would not route Russian traffic directly turned out to be this and not a broken preset. The lock stays the default, because the provider does have a reason for it, but it is no longer the end of the conversation: a switch under the selector hands control back on the machine of the person who owns it, with the plain warning that the provider's support will not troubleshoot a connection routed by hand. It is off unless it is turned on, a subscription cannot turn it back off, and with the lock in place the selector still never overwrites the provider's choice.

**6**:
Traffic enters a ready-made Xray config through the socks bridge the client opens, not through the inbounds the config itself declares, so a rule its author scoped with inboundTag to his own inbounds never matched anything. On the subscription this work was tested against that is his last rule, everything from his inbounds to proxy, and with it dead the config falls back on whichever outbound happens to be first in the list. Nothing said a word about it. The bridge now joins the scope of a rule that covers every one of the config's own user-facing inbounds, which is the case with nothing to guess, since an author who does not distinguish between his inbounds has no reason to distinguish ours. A rule naming only some of them is left exactly as written, because he separated them deliberately and picking which half we belong to is not ours to decide, and so is a rule naming an inbound the config never declares. The inbound of his API does not count, as it carries no traffic. Anything still scoped to an inbound that receives nothing here is named in the log rather than failing in silence.

**7**:
A subscription that asks the client to hide its settings was hidden only while its own profile was the one running. Stop the tunnel and the editor opened on every other group, UUID, Reality keys, address and port in plain sight, and the Disconnect button was all it took. The lock now reads the policy stored with the group itself, so it does not depend on what runs. Two more ways out went with it: the group editor copied the links of every profile in the group at one click, and the local HTTP API answered a request for a profile's configuration with the whole outbound. The one lock a person is meant to lift by hand, routing, is untouched and still lifts, because that one is about their own machine and not about their provider's keys.

**8**:
The rule editor asked for a process name and for an outbound inside a ready-made config as free text, while the client already knew both. The list of applications was sitting behind the per-app window next to it, and every imported config names its own outbounds. Both are completions now. The scan moved out of that window so the two share it, and the tags are collected across every profile that holds a ready-made config, because a routing profile is not tied to one of them. Five fields also gained a line saying which of the two layers they act on, written where they are used rather than in a help page nobody opens: the outer layer is the client's own routing and the only one that knows about processes, the inner one lives inside the provider's config and is the only place his outbound tags exist.

**9**:
Switching between the simple and the advanced interface was an item in the Hidden menu, which is a reasonable place for Debug Info and no place at all for the one setting that decides what the whole program looks like. It is in Preferences now, under Language and Theme, where the pair of them already answers the question of how the client should look, and it asks to restart the way a change of language does. The entry in the Program menu stays, the copy in the Hidden menu is gone, and the simple interface grew the mirror of it in its own settings, so the way out and the way back are in the same place.

**10**:
The simple interface showed latency and nothing else, and the one question people actually ask about a tunnel, how fast is it right now, sent them to the advanced window to find a menu. A link under the server name measures the live connection with the same core measurement the advanced window runs, reports the two numbers in place, and says in its tooltip that the measurement pumps real traffic which the provider counts against the subscription. It appears only while something is connected, because the measurement follows whichever outbound carries traffic and on a stopped tunnel there is none. A result is cleared when the connection goes away, since a number measured through one server says nothing about the next.

**11**:
The simple interface could pick a routing scheme and nothing else. One site that has to go straight out, a bank that refuses foreign addresses, the office network, and the only way to say so was the advanced editor, which is a constructor of five fields for a person who came to type one line. There are two boxes now, straight out and through the tunnel, one address per line. The prefix the editor demands is written by the client: a bare name becomes a suffix that covers the site and everything under it, an address or a subnet becomes an address rule, a pasted link gives up its path, and the star people type out of browser habit is dropped because the suffix already means it. Anything the client cannot read is left alone and named line by line instead of being guessed into a rule about something else, and the prefixes themselves still work for whoever wants to be exact. Rule sets are refused here, because a set has to be declared in the config and a reference to one that is not would stop the core from starting. The rules live in the settings for the same reason the per-app choice does, they have to survive a change of preset and a subscription update, and they are placed just before the routing profile's own rules so an exception wins over the scheme it is an exception to. Addresses and names go out as separate rules: inside one rule the core requires every field to match at once, so a single rule saying "this bank and this subnet" asked for a name that ends one way and resolves into the other and matched nothing at all.

#### 1.4.21

* Keep the routing of a full Xray config pasted as one object **1**
* Stop promising routing that a ready-made config never gets **2**
* Read an empty per-app list as empty, not as an application called 0 **3**

**1**:
A full Xray config pasted as a single JSON object was classified by one test: its outbounds carry an element with a protocol, therefore it is a list of servers. The parser then took that array alone and cut it into one profile per node, dropping routing, dns, balancers and inbounds without a word. The person ended up with working servers and no rules, which is the state behind every report that routing does not work with a JSON config, and only a JSON array ever became a config that runs as it is. A single object is now a config when it carries a non-empty outbounds array together with something only a config carries: non-empty routing rules or balancers, non-empty dns, inbounds, policy, api, observatory, burstObservatory or fakedns. A key on its own is not evidence and an empty section is not either, because panels do ship an empty routing next to a plain list of servers. One further shape counts: outbounds linked to each other through the dialer proxy of their stream settings, including the download leg of XHTTP. That is how a fragmentation chain is generated, it carries no config section at all, and splitting it breaks the chain silently. The link has to name a tag that exists in the same object, so a dangling reference stays a broken list rather than becoming a config that cannot run.

**2**:
A full sing-box config is handed to the core as it is, so none of the client's routing applies to it. The running state recorded that correctly, but the reader of that state took it for "nothing is running" and fell back to the globally chosen profile, and everything downstream believed it. The window title named a profile that was not in play, and the rule editor let a person add a rule to it, saved the rule, asked for a restart and changed nothing after it. The two states are told apart now, the title drops the name, the routing menu checks nothing, and the rule editor says plainly that the running profile is a ready-made config its rules do not reach.

**3**:
A provider with no per-app list sends the header with a placeholder rather than leaving it out, and one of them sends a zero. That came back as a list of one application named "0", and the generator put a process-name rule for it ahead of every rule the person had set. Nothing was routed wrong, since no process is called that, but the rule sat in every config. The placeholders are matched whole and never by prefix, because 0ad.exe and offline-game.exe are real programs, and the check runs before the base64 step, because one of the placeholders is itself valid base64.

#### 1.4.20

* Name the leftovers of another VPN client, and offer to remove them **1**
* Stop calling a requested stop of the core a crash in the log **2**

**1**:
A report came in where the tunnel never started: seven attempts, every one of them ending in "configure tun interface: The device is not ready for use", with administrator rights in place, the driver present and signed, and no network filter running. The only thing out of place on that machine was three dead adapters of another VPN client, disabled, on the TAP driver it had left behind. The device census already collected them and the diagnosis still said nothing, because its checks look for our own adapter and a disabled foreign one is somebody's own choice. That is now the last and weakest verdict: when nothing else explains a refusal, the client names those adapters and says what they do. Diagnostics gained a check of its own for them with a button that removes them, and the rule behind the button is narrow on purpose — a network device on a TAP driver that carries a device problem code, which is to say one that is not working. A working adapter of another client is never touched, neither is our own driver, and the names are shown before anything goes. Removal takes the same path the device manager takes, directly when the client already holds the rights and otherwise with one elevation request for the whole batch instead of one per adapter.

**2**:
Windows answers TerminateProcess exactly as it answers a crash, and Qt brings that in as a crash. The handler that reports an exit learned to tell the two apart a while ago, the one that reports an error did not, so every stop the client itself asked for still printed "core process error 1: Process crashed" in red. That line is the first thing anyone opens a support log to read, and it sent this very investigation down the wrong road for a few minutes. A stop we asked for is logged as what it is now.

#### 1.4.19

* Ask for a subscription by the other path when the first one does not answer **1**

**1**:
A subscription that will not update leaves the person with the servers they already have and no way to get newer ones, and the reason is usually one of two opposite ones. The provider's own name is blocked by the person's ISP, and then the request has to go through the tunnel. Or the tunnel is up and dead, which takes the request down with it, and then the request has to go out past it. The client now tries the other path once after the first one fails, and only where there is another path to try: with a running profile it asks through the core after a direct attempt, and past the core after an attempt that went through it. In Tun Mode both paths end in the same tunnel, so nothing is repeated there, and with nothing running there is nowhere to repeat it through. The mirrors a provider named keep their place in the queue and are asked the same way.

#### 1.4.18

* Come back from an update the way the client was left, not in front of everything **1**
* Say once that an update installed itself **2**
* Give a latency test five seconds instead of three **3**
* Ask the country check by address when the core's resolver has nothing to say **4**

**1**:
The client installs updates by itself, and it came back by putting its window in front of whatever the person was doing. An update that starts in the tray, with the window closed, has no reason to open it. The updater cannot be told otherwise: the copy that performs the install is the one the previous version shipped, so an argument added today would only start working one update later, and on Linux the updater is a third-party program. The client therefore writes down how it was being held before it leaves. A window closed to the tray comes back to the tray, a minimized window comes back minimized, and an open window opens as it did. The note is cleared by the start that reads it, so it describes one restart rather than every later one. In the simple interface the minimized state belongs to the face alone, because the engineering window is hidden right after it is built and a minimized window is one macOS keeps in the Dock anyway.

**2**:
An update installed in the tray said nothing at all. The client announced that it was about to restart, came back silently, and whether the new version was the one now running could be seen only in the log. It says so once now, as a line in the window while the person is in it and as a system notification when the window is not there, and only when the version the update was aiming at is the one that started. The question about installing updates by itself, which is asked once per version and waits for an active window, was calling itself back every twenty seconds for a window that was never going to appear, so with the setting already on it asks nothing and just records the version it came back as.

**3**:
A config that balances between its own nodes has to rate them before anything can route through it, and three seconds was not enough for that. A provider's profile came out of the test without an answer while the same node was carrying the browser's traffic perfectly, which is the kind of verdict that sends a working server to support. The default is five seconds now, and an installation still holding the old three moves with it, because a default alone never reaches an installation that has already stored a value. A figure somebody set for themselves is left alone, and the extra allowance the first request of a test gets is unchanged.

**4**:
The country under the connection is looked up through the core, so the names of the lookup services are resolved by the core's DNS, and under a tunnel that resolver sometimes answers nothing at all. Three services in a row then died at ten seconds each, the label stayed empty, and the log filled with lookup failures for names that resolve fine anywhere else. The chain now asks Cloudflare's trace at 1.1.1.1 second, which carries the country and needs no name to reach. When a named service does fail, the client resolves it itself, over DoH to 1.1.1.1 and 8.8.8.8, both asked by address so that step needs no name either, and asks that same service at the address it got, with the name in the Host header and in the certificate check. One attempt is capped at six seconds instead of ten, so the chain actually reaches its later entries inside the budget it always had.

#### 1.4.17

* Read a header sent twice as its last value, the way the provider policy already did **1**

**1**:
A subscription answer carries the same header twice as soon as anything sits in front of the panel: the panel sends its own, and the proxy appends another. The client read those by two different rules. The provider policy took the last value, so `hide-url`, `tun-enable`, the per-app lists and the address headers could be overridden from the front. The title, the announcement, the support link, the web page, the user info and the update interval went through a lookup that returned the first value instead, so there the panel always won and nothing in front of it could change what it said. There is one rule now, and it is the last value, because the end of the list is the only place anything in front of a panel can write. The metadata a panel can put in the first lines of the body is untouched, and a header still beats such a comment.

#### 1.4.16

* Let a provider move its subscription to another domain, and name the hosts to fall back to **1**
* Write down in the README every header a subscription response can carry **2**

**1**:
A blocked domain is the usual way a subscription stops working, and the way out of it was the user retyping an address or writing to support. The panel already configures the client through the headers of its answer, so the address now travels the same way. `x-fsnt-sub-domain` names the host the subscription lives on from now on, and only the host changes: the path and the query carry the subscriber's token, and the port follows only when the header names one. The new address is fetched once and has to answer with servers before it is stored, so a typo in a panel's configuration cannot cut every client off at once. That covers a planned move, where the header still arrives from the old domain. `x-fsnt-sub-mirrors` covers the other case: the list is stored while the subscription is still reachable and comes into play only when the current address does not answer at all, and the mirror that answered becomes the address the group updates from. Both are honoured on https alone, because on plain HTTP anyone on the path can write them and a move is permanent, and both take a bare host or `host:port` and refuse anything carrying a scheme, a path, a query or credentials. The client says once that the address has changed.

**2**:
The client acts on about twenty headers of a subscription answer, and none of them were written down anywhere, so the only way to find out what a panel can say was to read the parser. The README now lists every one of them with what it does, says that a switch takes true, 1, yes, on and their opposites and that an absent header is not false but a restriction that is simply not in force, names the two that are read and kept while nothing acts on them yet, mentions that a panel which cannot set headers can put the same values in the first lines of the body and that a header wins over such a comment, and ends with an nginx block that sets a realistic set and the one command that reads back what a client was actually given.

#### 1.4.15

* Give the first request of a latency test room for the connection it sets up **1**
* Name the leg of a probe that did not finish, instead of a bare deadline **2**
* Wait for a config's observatory before testing through the balancer that picks by it **3**

**1**:
A test makes two requests and reports the second one. The first pays for the whole setup before its own first byte: the node's name resolved, TCP, the proxy's handshake, which for REALITY is a round trip of its own, then TLS with the test target and the GET. The second rides the connection the first one left open and pays for none of that. Both were held to the same three seconds, and the allowance on top of them went only to a tunnel endpoint that was still coming up inside the first dial, so an ordinary VLESS node got none of it. At 200 ms to the server the setup alone eats more than the entire budget, which is why a node that answered a browser perfectly came out red for everyone far from it and looked fine to everyone near it. The first request now gets seven seconds of its own above the configured timeout. The figure that is reported still comes from the second request, so nothing about the measurement changed.

**2**:
"context deadline exceeded" names no stage. A node that never took the connection read exactly like a test target that answered slower than the budget allowed, and both came out as the same red server, with the difference visible nowhere except the log the user sends when he says the server works. How far the request got is now recorded through httptrace, which the transport drives itself over whatever dialer the outbound hands it, and the leg that stopped is named: the hop to the node, TLS with the test target, its answer, or a connection that was already open and went quiet mid-request. That last one is what a session cut from outside looks like, and until now it was indistinguishable from a node that was never reachable at all. The error underneath is kept whole.

**3**:
A full Xray config whose routing picks an outbound by leastPing routes nowhere until its observatory has rated a node. The strategy answers with an empty tag, the route resolves to nothing and the request fails at once, which is why no timeout ever helped here: nothing about it was slow. The plain observer probes its subjects one at a time and sleeps ten seconds between them by default, so the first rating arrives long after the test has given up, and a provider's balancing profile came out dead with every node in it working. The test now waits for that first rating, up to twenty seconds, and only where there is an observatory to wait for, so a config without one costs nothing. The wait runs after the core is up, because the observatory's own probes resolve their names through it, and all configs wait at the same time, so the cost is the slowest of them rather than their sum. The timeout aborts nothing: a config whose nodes are all genuinely dead still has to come out of the test as dead.

#### 1.4.14

* Put the reading of a pasted config under test, where the names of its nodes come from **1**

**1**:
Reading the outbounds of a config somebody pasted in whole is pure logic, and all of it sat inside the file that draws conclusions from it, where no test could reach it. That is where the address of a profile comes from, and its SNI, and since the previous release the list of every node it dials. Xray keeps one spelling of a key and which one is unknown, so disagreeing spellings are not a value but an absence, and inventing an address for them would pin a name the core never dials. Only VMess and VLESS read vnext, the rest read servers and do not see a vnext list at all. None of that was covered. The reading now lives on its own and carries twelve cases: a provider's balancing profile with a node per country, the infrastructure outbounds that dial nothing, repeated names, disagreeing spellings, mixed key case, which protocol reads which list, an inline address replacing the list, the sing-box groups that have no address of their own, and configs with nothing usable in them. Nothing about behaviour changed.

#### 1.4.13

* Offer the iCloud Private Relay switch only on the system that can actually flip it **1**
* Read the rest of the support report as UTF-8, whatever the console utility answers in **2**
* Find the network drivers in the driver store by class, not by its translated name **3**
* Wait for the core to come up, instead of refusing the first lookups of every start **4**
* Resolve every server name a config dials before the tunnel takes the routes, not only the first **5**

**1**:
The setting turned Apple's relay off for the network while the tunnel was up, and the text under it pointed at System Settings and warned that other Apple devices on the same network would be affected too. Both of those are macOS. The switch itself is a key in the SystemConfiguration preferences, and only macOS can write those, so on Windows the setting had no lever at all. What was left of it there was the refusal of the two relay names in DNS, and that alone does not bring down a relay that is already running, because the device keeps the addresses of its ingress nodes from the previous session and reaches them by IP. The setting is now offered only where it works, and it does nothing anywhere else even when an older profile carries it switched on.

**2**:
1.4.12 asked the console to switch to UTF-8 with chcp before every command, and two files out of six still came back in CP866. systeminfo and tasklist ask the console for its code page and follow it, while ipconfig and net take the OEM one whatever the console says. The report now decides by the bytes rather than by what was asked for: output that already is valid UTF-8 is kept untouched, and anything else is converted from the code page the system reports, so it stays right where the OEM page is not 866 either.

**3**:
The driver store section came back empty from the very machine it was built for. The filter kept the records whose class value read "Net", on the assumption that pnputil translates the names of the fields but not that value, and on a Russian system it matched nothing at all. Records are now picked by the GUID of the network class, which is never translated. And when nothing matches, the beginning of what pnputil answered is kept: an empty store, a format that was not understood and a refusal for want of administrator rights all read the same in the report, and there was no way to tell which had happened.

**4**:
Xray starts before sing-box and asks for the address of its own server straight away, so a refusal in that moment is how the client works, not a fault. It refused instantly all the same: "sing-box instance is not up yet" while there was no instance, and then, once there was one, a refusal from the socket itself while the interface monitor had not yet found a network. Xray spent its retries on those refusals within milliseconds and gave up, and the system resolver went on repeating the same queries for a minute with nothing answering them. Measured on a customer's machine, two seconds passed between Xray's first line and the core reporting itself started. The lookup now waits for the instance and asks again while the answer is only that there is no route yet, both within one deadline. A name that was resolved before the start is still answered from the pinned table ahead of all of this, so the wait never stands in the way of the server's own address.

**5**:
What the client resolves before it connects is answered from a table inside the core, so the name of the server is never asked a second time once the tunnel holds the routes, where on Windows with strict routing there can be nothing left to ask it of. That table was filled for one name: the address of the profile, which for a full Xray config is its first egress. A provider's balancing profile carries a node per country inside one config, so eight names out of nine were left to be resolved later, and on a customer's machine one of those eight was exactly what failed. Every name the config dials is now listed before the start. The resolver is still validated against the first of them, as it was, and the rest are asked of that same resolver through the transport it already has up, which is why they go in one round and not in a round per name. A name that does not answer is simply not pinned and is asked later, the way all of them were until now.

#### 1.4.12

* Say why the tunnel did not start, instead of offering a core reset that cannot help **1**
* Refuse a start Windows has already made impossible, instead of waiting out the fifteen seconds **2**
* Check the tunnel driver and the network devices, and put the answer in the support report **3**
* Find the DPI and VPN drivers that a renamed process hides **4**
* Write every refused start into the log, not only the ones nobody was watching **5**
* Read the Windows parts of the support report as UTF-8, like the rest of it **6**
* Stop calling an ordered core shutdown a crash

**1**:
The window for a tunnel that did not come up offered to reset the core, whatever the reason had been. When Windows itself refuses the adapter, resetting the core changes nothing, and the only thing the client suggested was the only thing that could not work. The client now asks Windows first, before it says anything: the state of every network device and of the tunnel driver. It then names what it found. Windows unable to finish setting up new network devices at all, which it reports as device problem code 56 and which no reinstall of anything touches. A driver installation put off until the next restart. An adapter disabled in the device manager. An adapter the previous attempt left behind and Windows is still unloading. A driver registered at a path with no file at it, which Windows words as "cannot find the file specified" and which is usually an antivirus deleting the file. A driver file whose signature does not hold. The window offers to collect the support report instead of the reset, and the reset is still offered when nothing on the device side explains the failure.

**2**:
Wintun waits about fifteen seconds for Windows to hand over the adapter, and every attempt that fails leaves a device operation behind that Windows takes minutes to finish. The next attempt queued another one behind it, so the waiting grew with each try. The devices are now read before the start, and a start that cannot succeed is refused at once, with the reason. Windows unable to configure new network devices, an installation waiting for a restart, the adapter disabled, the previous adapter still unloading. An adapter merely left over from an earlier session is not refused and the start goes ahead, because Wintun takes those over by itself.

**3**:
The report carried the system, the network settings, the routing table and the logs, and nothing at all about the devices the tunnel is built on. The machine where the tunnel would not start had been answering the question in one line from the first minute, and there was nowhere in the report for that line. It now holds every network-class device with its state and its problem code, the tunnel driver service with the path it is registered at, whether the file is there, how large it is, which version it is and whether its signature holds, the network filter drivers that are running, and the network-class drivers in the driver store, where a failed installation leaves its duplicates behind.

**4**:
The conflict check looked at process names. GoodbyeDPI, zapret and ByeDPI cut traffic with the WinDivert driver, and renaming winws.exe is enough to leave that list while the driver stays in the stack and carries on. Running drivers and services are now matched by name as well: WinDivert, the TAP adapters, Netfilter SDK, ZeroTier, Cloudflare WARP, the OpenVPN and WireGuard drivers, and the network filters of the common antivirus products.

**5**:
The error the core returned reached the window, and the log kept it only for starts nobody had asked for. The support report is built from the log, so the reason a start had failed was missing from exactly those reports that were collected because a start had failed. Every refused start now writes its reason, whoever asked for it.

**6**:
Three files of the report came out in the console encoding while everything around them was UTF-8: the system information, the network settings and the account. On a Russian system that is CP866 against the CP1251 that a reader would assume, so those three were read through a converter, or not read. The console is asked for UTF-8 before each of those commands now, and the whole report is one encoding.

#### 1.4.11

* Check direct DNS through the core's network interface, including while another Throne tunnel is running
* Distinguish unanswered DNS requests, responses unsuitable for the tunnel, and responses without a VPN server address
* Allow subscription import before the first connection when system proxy mode is selected, and show the actual import error

DNS selection and diagnostics no longer send their probes through the current tunnel or reuse its DNS cache. Resolver checks use the same physical egress as the core, with certificate validation for encrypted DNS. A failed tunnel preflight leaves the existing connection running. Explicit proxy settings remain enforced when importing subscriptions.

#### 1.4.10

* Fix websites failing to open in TUN mode when IPv6 is disabled

The IPv6 leak protection added in 1.4.8 rejected connections after protocol sniffing had already accepted TCP. Browsers could select that connection and then fail instead of trying IPv4. IPv6 is now refused before the handshake, including under sustained load, while DNS over the tunnel's IPv6 address remains available. Tunnel DNS no longer returns AAAA addresses while IPv6 is disabled. The same protection applies to raw routing profiles and custom DNS settings. IPv6 stays inside the tunnel, and system proxy mode keeps its existing behavior.

#### 1.4.9

* Hide the server a subscription update removed instead of listing it twice, and keep its connection until you disconnect **1**

**1**:
An update that replaced the server the tunnel was running on left both of them in the list, the one that was gone and the one that came in its place, under the same name and with nothing to tell them apart. Deleting it was not an option either, because that meant cutting the connection in the middle of a refresh that nothing had asked to interrupt. It now leaves the group the moment the update lands, so only its successor is listed, while the session on it carries on untouched. When you disconnect, it is deleted and the selection moves to the successor: the profile with the same name, or the one whose name differs only by a tag, since a provider rewriting "[25 Gbps]" to "[20 Gbps]" is the same server to everyone except an exact comparison, and otherwise the first in the group. A profile left behind by a client that was closed while connected is collected at the next start, before anything is resumed, so a server the subscription has dropped is never brought back up. The setting that allowed an update to stop the active profile is gone with it, since no update stops anything now.

#### 1.4.8

* Stop IPv6 from leaving outside the tunnel **1**
* Stop switching iCloud Private Relay off by default **2**
* Move sing-box up to the WireGuard fix **3**
* Ship Russian and English only **4**
* Save the log from the simple window too
* Reword the interface texts that strung two sentences together with a semicolon
* Everything upstream brought along: a routing profile per group and routing imported from a subscription, DNS served to the other devices on the network, countries excluded from the auto selector, a reconnect when a subscription update replaces the running profile, a remote API for connections, warp and profile editing, the title bar following the theme, a freeze on opening the routing profile editor and another on the first outbound popup, an Xray connection leak, a newer Xray and the rest

**1**:
IPv4 went through the tunnel while IPv6 went straight out to the provider, so a site reachable over both saw the real address beside the chosen one. The tunnel never took an IPv6 address of its own, and without one the core does not claim ::/0, which leaves the system nowhere to send IPv6 but the physical interface - an unticked IPv6 box meant let it out rather than do not route it. The tunnel now always carries an IPv6 address, and with the box unticked the traffic is refused inside the tunnel instead of going around it. Four more places had to hold for that to mean anything. The tunnel's MTU has to be at least 1280 or no address is assigned at all, so that floor is now enforced in the settings window, in the API and again when the config is built, since a database from an older build can still hold a smaller number. A routing profile taken verbatim is finished before the built-in rules exist, so the refusal is put at the head of its own rules instead. The excluded ranges carried 91 IPv6 prefixes, most of them from geoip, and a prefix kept out of the tunnel's routes is one the tunnel never sees, which is also how the refusal never applied to it. And the loopback exclusion on Linux asked about the checkbox rather than about what the interface actually carries.

**2**:
Apple does not offer the relay in every country, and where it is not offered there is nothing for the switch to turn off. Both ways the client did it, the system toggle and NXDOMAIN on the relay's own names, make the device announce the network it is on as incompatible with iCloud Private Relay and name the person's own Wi-Fi while doing it, so everyone got that notice to fix a leak most of them never had. The switch is still under DNS for whoever the relay really does get in the way of. The stored value moves to a new key, because the old default was to block: every existing database holds it, there is no telling it apart from a deliberate choice, and without the move the new default would have reached fresh installs only. A relay left switched off by a session that did not finish is still repaired when the core next starts, which never depended on the setting.

**3**:
A WireGuard outbound could stall and stay stalled until the profile was restarted. The core moves up to the point where that is fixed and brings the don't-fragment and GSO fixes along with it. The rebuilt sing-tun that comes after it is left for a release of its own, since it replaces a hundred and twenty-six files and wants a run on Windows before it ships.

**4**:
The client's own strings were never translated into Chinese or Farsi, and by now that is most of the window - of 4154 strings 1647 were empty in the Chinese file and 3324 in the Farsi one, the language switch and its own description among them. Picking either of those got a mix of older translations and English, which reads worse than English on its own. The stored numbering is unchanged, so nobody else's choice moves, and whoever had picked Chinese or Farsi gets English, which those two were already falling back to for every string nobody had translated.

#### 1.4.7

* Stop the wheel from changing the dropdown the page was only scrolling past **1**
* Keep the wheel off the fields of the advanced dialogs as well **2**
* Say why a download failed in the language the rest of the window is in **3**
* Say why the connection dropped when the core is not coming back **4**

**1**:
The settings page is taller than its window, so it scrolls, and a dropdown takes the wheel for itself the moment the cursor is over it. Scrolling the page therefore changed whatever field the pointer happened to be over - the theme went from dark to system on its own, and Save wrote that choice down with the rest of them. Nothing said it had happened, and the field that moved is not the one being looked at. A wheel over a dropdown now leaves the field alone and scrolls the page, which is what the gesture was for. It no longer leaves the keyboard in the field it passed over either: that only showed on Windows and Linux, where a dropdown takes focus from the wheel, and it meant the next arrow key changed the field as well. An open list scrolls as before, and a click, Tab and the arrow keys still work on the field itself.

**2**:
The advanced dialogs are built from .ui forms and hold plain combo boxes and spin boxes, with the same result: thirty-odd fields across a dozen forms, and the profile editors mounted at runtime from any of thirty more. A guard each dialog has to arm for itself would miss the editors mounted later and every form added after it, so it sits on the application instead. A wheel over a field that holds a value is left unaccepted, Qt carries it up to the page, and the page scrolls. A field that comes with Qt::WheelFocus loses it when it is polished, because focus is handed out before the event is delivered and no filter can hold it back - without that the page scrolled and the keyboard stayed behind in the field the pointer passed, where the next arrow key changed it again. Scroll bars keep their wheel, it is what they are for.

**3**:
A subscription that would not update reported it half in one language and half in another: "Не удалось загрузить подписку: Error transferring webhook.site - server replied with status code 404". The tail came from Qt, and it could not have come out in Russian - Qt's own translations are in none of the packages we build, the Windows one has no translations directory at all, and the Linux one has them deleted on purpose. That same string also spells out the whole address, subscription token and all, which is why it had to be stripped of URLs before it could be shown. The reason is now worded in the client: the HTTP status when the server answered, and what went wrong when it did not - a name that does not resolve, a refused connection, a proxy that did not let the request through, a server that never replied. It reads better than the string it replaces, it carries no address, and every download reports it the same way, not only subscriptions.

**4**:
"The connection dropped" was all the window said, and when the core could not be started again it was the half that mattered that went missing: the tunnel was not coming back on its own, while a bare dropped connection suggests waiting. The exit that carries that reason was the one the panel ignored, since a core that never connected normally belongs to a failed attempt, which reports itself. After a drop it is the failed restart, and the message now says so. What it says is a category, not the line from the log: that one is the system's wording in English, or the core's own output, and the log keeps it either way. Only the two cases the client can really tell apart are named - the core would not start, the core stopped with an error - and for everything else the message stays as it was, because a provider ending the session and a network change look the same from inside the client and a guess would be worse than the plain fact.

#### 1.4.6

* Download the routing databases on a fresh install before anything asks for them **1**
* Strip the invisible characters a pasted subscription link brings with it **2**
* Show what the support report is doing while it is being built **3**
* Stop the latency test from animating over a batch that never ran **4**
* Report the real end of connecting and disconnecting, and the reason a start failed **5**
* End the update download's progress when the download ends, not two minutes later **6**
* Show the work behind the buttons that used to go quiet **7**
* Say which diagnostic check is running and which is still waiting its turn **8**
* Say why the connection dropped, not only that it did **9**
* Let go of the windows that would not close **10**
* Report what used to answer to the log alone **11**
* Stop the engine from refusing the starts it asks for itself **12**
* Keep the credentials out of the support report **13**
* Stop losing what was never asked to be deleted **14**
* Apply a subscription refresh as one transaction **15**

**1**:
geoip.dat and geosite.dat are not shipped with the client, and without geosite.dat no Xray config builds at all. On a fresh install the first thing anyone does - measure the latency, or connect - therefore failed, offered to download the files, and left the measurement that triggered it to finish against a config that could not be built: every server came back as no answer. Waiting for the download and pressing the same button again worked, which is not something a person should have to work out. A start now fetches whatever is missing in the background without asking, the latency test waits for that download and runs itself when it ends, and a start that the prompt did download the files for continues on its own instead of needing a second press.

**2**:
A link copied out of a messenger or a document carries characters that are not shown: a non-breaking space, a left-to-right mark, a BOM, a line break where the link did not fit the column. Qt counts none of them as whitespace, so trimming left them in place, the request went to an address that was not the one on screen, and the subscription would not open - for a link that opened perfectly well in a browser, and that someone else could add from the same message. The link is now cleaned of invisible characters and of any whitespace inside it before it is used, in the add dialog, in the group settings and in every subscription request, and the field shows the cleaned link so what gets used is visible.

**3**:
Building the report polls the system and packs an archive, which on Windows takes the better part of a minute. The menu closed and nothing else happened - no line, no bar, no way to tell whether the button had worked at all - until a message box appeared at the end. It now opens a window that names the step it is on and fills a bar across the eight of them, and that same window reports the finished archive with a button that opens the folder it is in.

**4**:
Without geosite.dat the latency test dies in about a millisecond - the generated DNS section names geosite:private, the config will not load, and the whole batch fails at once. The button went on spinning and the dots went on moving for twelve seconds anyway, because the panel cleared that state on a timer instead of on the end of the run. It now waits for the run to report itself finished, which it does in the same millisecond the batch does, and writes to the log how many of the servers answered. A long measurement can be stopped by pressing the button again, which the code offered already but could never reach, since a button disabled while busy receives no clicks. A test started before the routing data is there waits for the download and runs itself when it arrives, and it opens that wait before asking for the download rather than after - the files can land in between, the answer then comes from inside the call, and the button was left spinning under "downloading" with nothing on the way.

The poll that used to decide the end is no longer allowed to: either of its conditions could fire a few milliseconds before the engine reported the batch done, and the answer that arrived afterwards was discarded, leaving the engine holding a session the window thought was finished.

**5**:
The ring around the connect button ran on a timer of its own. A start that failed - no server to connect to, the core not answering, a configuration that would not build, the kill switch not armed - left the ring finishing its turn and then showed the same idle state as before, with the reason nowhere on screen. The panel now follows the engine's own start and stop signals, holds the waiting state until the transition really ends, and keeps the failure's reason until something else happens rather than letting the next refresh wipe it. Switching servers while connected no longer cancels its own wait. The tray menu shows the same two states and refuses to toggle the connection or change the server in the middle of a transition.

**6**:
The notice shown while an update downloads is drawn with a countdown ring, and it was asked for exactly 120 seconds - an animated indicator of a download that nobody was measuring, which ran out long before a slow download finished and kept turning long after a fast one had. None of the ways out cleared it either, so a download that failed to start left "Downloading the update…" counting down on top of the error box. The notice now has a mode with no deadline, where a short arc travels around the card for as long as the work runs, and it is cleared when the download ends, on every path out of it.

**7**:
Update all now queued its work with no result handler at all, so the window stayed exactly as it was and the errors went only to the log, which the simple window does not show. Save closed the window while the tunnel it had just asked to restart was still going down, so a restart that failed was reported nowhere. Check for updates sat silent for up to ten seconds against an API that is often unreachable from where this client is used. Each of them now shows that it is working and says what came of it, and each one ends on the event rather than on a timer. The add-subscription dialog says when it is waiting behind another subscription's update, and it can still be closed while it waits.

**8**:
The checks run one after another, and every one of them showed the same waiting state from the moment the window opened, so there was no telling which one the window was on. Each row now says whether it is in queue or being checked, and the buttons that fix something report what they did. A transport change the system refuses - the full tunnel needs administrator rights to create its network adapter, and without them traffic keeps going outside the tunnel - now says so, where before it looked no different from one that worked.

**9**:
The ring around the connect button reported the failures of attempts it had started and dropped everything else. A tunnel that went down under a working connection - the provider ending the session, a device limit, the network changing - left "Disconnected" on screen with nothing beside it, because the panel was waiting for nothing at that moment and the handler returned on exactly that. Only an unexpected exit reaches it, so there is no deliberate stop to mistake this for. The reason also stopped being cleared on the strength of "connected": the core's exit arrives before the state turns over, so the clear wiped the reason in the same frame it was set.

**10**:
Three windows in a row were written to refuse to close while they worked. The support report is the worst of them - on Windows its collection runs through about a minute of back-to-back process timeouts, and for all of it a modal window stood over everything with the cross and Escape going into a blocked reject. Each of them can be left now, and what they started reports where it can be seen. The power button no longer reads a press during a transition as a request to start another one either: pressing a spinning ring means stop, and it used to add another twenty-five seconds of waiting instead.

**11**:
Switching to the system proxy mode reported success whatever happened, although it refuses in headless mode and when the mixed inbound is off, so the button read Connected over traffic going straight out. Pressing the provider's button again for a subscription that is already there, which is how most people update, sent its refresh to the log alone - a captcha or a device limit left the same list on screen without a word. A deletion whose transaction fell through was reported as a deletion. Changing autostart printed a fixed line about the Windows elevation prompt rather than the reason the system gave, which someone on macOS read about a system they are not running.

**12**:
start() returns while still holding its lock - the lock is released at the end of the worker that brings the profile up - so any start taken from inside another one is certain to make the next fail. Three places did that: restoring the remembered system proxy and the remembered Tun when the core comes up, and a provider policy that changes the tunnel mode. Each asked for a restart it did not need, since the start they run inside was about to do the work, and the request the person actually made came back as "Another profile is starting...". The first of them happened on every launch that resumed a connection.

The other refusals in that family: a start deferred behind another server's DNS lookup was never answered at all, a stop arriving during a profile switch was dropped without a word, the one retry after the routing data arrives was spent by checks that refused it, a ranking in flight had its own flag cleared by the next start and then moved the connection back to its pool by itself, and the mark that says a restart is answering an authentication challenge was not cleared when that restart was refused - so credentials given for one session were kept for the next. The url test method is also set under the session that reads it now, rather than on whichever thread asked for the test.

**13**:
The report masks the subscription URL, and then copies the whole log directory in beside it, which carries the same URL and a good deal more in plain text. A scanned QR went to the log whole - that is a vless:// link with its UUID, password, Reality key and short id, or a subscription URL with its token. The session header printed the command line, and on Windows and Linux a throne:// deep link arrives as an argument, so the subscription URL was written at every start, past the level filter, into the rotated copies and the crash logs. A config that failed to decode had its entire text put into the error, which the client logs - every profile's credentials, with no debug flag needed. And provider_policy_json was printed verbatim under a comment saying it holds no credentials, although every unrecognised header of the subscription response is kept in it. All four are closed. What a core running at debug level prints of its own accord is not: that is the deliberate dump, and it is what support asks people to turn on.

**14**:
Inserting profiles returned nothing and swallowed its errors, so a subscription refresh that cleared the group first and then failed to write the new rows reported "Added N profiles" over an empty list. Remove invalid asked the core about every profile and read "the core is not answering" as "invalid", emptying the group. Remove repeated worked from a list read before its own confirmation dialog, and wrote servers that arrived meanwhile out of the group. Clearing unavailable servers after a latency test took its scope from the first profile of the first batch and ran over everything tested, including groups whose owner never asked for it, and ran after an interrupted test as well. Deleting a subscription from the simple window left the started profile id naming a row that no longer exists, so auto-connect went nowhere on the next launch. Two modeless dialogs wrote their opening snapshot back over changes made elsewhere: the kill switch, the LAN inbound address, a routing profile imported while the window was open, and an update interval set by a provider policy that the list did not recognise.

**15**:
With sub_clear on, which is the default, a refresh deleted every profile of the group and committed that, then inserted the new ones in chunks of its own. A process that died in between - a quit, a shutdown, a crash during an automatic update - left the subscription empty, and the next launch showed a list with nothing in it. The two go together now. The parse moved ahead of the transaction, because the survivors of the clear can be worked out without deleting anything and holding the write lock across a parse would freeze the window on every refresh. Stopping a running profile of the group moved ahead of it too, since that call goes into the engine and waits on another thread. And transactions nest, because the delete and the insert each open one and SQLite takes no second BEGIN.

#### 1.4.5

* Keep the log of the session that broke instead of truncating it at the next start **1**
* Make the direct DNS fix in the diagnostics apply the address it finds **2**
* Fix the Docker image never reaching ghcr.io **3**

**1**:
Every start opened throne.log with truncation, and only a crash set the previous session aside. The run in which something went wrong was therefore gone as soon as the client was restarted, which is exactly what people do before collecting a report - support had taken to telling them not to. The previous session now rotates to throne.log.1 the way the size limit already did, and five are kept rather than three, since a rotation happens per run now and not only per four megabytes.

**2**:
The button wrote the address it found into the picked-resolver setting, which nothing reads while the automatic switch is off. The round ran, the configured address stayed where it was, the check went red again, and from the outside the button did nothing at all. It now writes the address itself, clears the picked one the way the settings dialog does on a manual change, and reports the result in a message box, since the log behind it cannot be seen from the simple window. The diagnostics report carries the state of the automatic switch and the last picked address as well.

**3**:
The image is built for ghcr.io, but the job never got that far. Its smoke test signed in to the web UI and then called /api/v1/status with the session cookie alone, which the API refuses - a browser would send that cookie from another site too, so the session's CSRF token has to come back in X-CSRF-Token. The call returned 401, the job failed, and the push step behind it never ran.

#### 1.4.4

* Fix a connection that reported itself connected and carried nothing **1**
* Choose the direct resolver out of eight instead of one, and say in the log what answered **2**
* Resolve the server's own address before the tunnel and never ask for it again **3**
* Fix groups and profiles failing to load on a database carried over from an older version **4**
* Show the whole explanation when a subscription will not open
* One interface mode in the client, not two **5**
* Everything upstream brought along: the Ctrl+K command palette, the about window, XDRIVE, per-profile Mux settings, native file pickers, better macOS Tun DNS handling and the rest

**1**:
The direct resolver turns our own server name into an address, and it does that for every new connection rather than once at startup. Since 1.3.15 it defaulted to plain port 53, and on Windows strict route has the core install a firewall filter that blocks port 53 on every interface except the tunnel's - the core's own queries included. So the tunnel came up, nothing resolved behind it, and the client went on reporting itself connected while every attempt timed out and started again. The default is an encrypted resolver addressed by number again, and installs still holding the old one are moved with it.

**2**:
The round that picks the resolver used to run only after the configured one had failed a single probe, which is no use against a resolver that answers once and falls apart in use. Every candidate is now asked at once, and asked for the name of the server about to be dialled rather than some neutral one, so a resolver that cannot answer for it is not chosen. Nothing that cannot survive the tunnel is chosen either. Which of them answered, and how fast, goes to the log - on someone else's machine that is the first thing worth knowing.

**3**:
The address is learned from that same round, before the tunnel has taken the routes and while everything still works, and handed to the core. Afterwards the name is answered without a single query leaving the machine, which is what keeps a session alive when the resolver behind it stops answering. A subscription moves, so it is learned again on every connect and kept for exactly one session.

**4**:
A column added to the schema needs a migration beside it, or databases made before it never get one. Four columns in the groups table and three in profiles had none, so a database old enough to predate them failed on every read, the subscription could not be saved, and the client sat in a restart loop.

**5**:
Upstream added a simple mode of its own, which hides the advanced options inside the advanced window, and it starts switched on. Anyone who left this client's simple interface for the advanced one arrived to find options missing and nothing on screen to say why. Someone who opens the advanced window has asked for the options, so the client keeps one mode - its own.

#### 1.4.0-beta.4

* Add DNS settings to route profiles
* Add enable/disable toggle for route rules and a shortcut to the route profile editor
* Add Ctrl+K command palette for commands and settings
* Show the matched route rule of each connection
* Allow routing a connection through a specific server from the connections tab
* Extend Mux preset and allow custom per-profile Mux settings
* Improve resolve domains
* Improve macOS Tun DNS handling
* Use native file pickers
* Fix UI freezes when editing route rules in large profiles
* Update Qt to 6.12 and Go to 1.27.2 **1**
* Add Homebrew cask **2**
* Add WebDAV backup **3**
* Update Xray and add XDRIVE transport **4**
* Fixes and Improvements

**1**:
The main macOS builds now require macOS 14.4 or newer; older macOS versions should use the `macoslegacy` build.

**2**:
Stable releases are now published to Throne's own Homebrew tap and can be installed via `brew install --cask throneproj/tap/throne`, which also handles moving the app to `/Applications` and removing the quarantine flag. Refer to the [documentation](https://throneproj.github.io/get_started/installation/#homebrew) for more details.

**3**:
Backups can now be uploaded to and restored from any WebDAV server (Nextcloud, a NAS, Yandex Disk, ...) through the Backup section of Basic Settings. The WebDAV credentials stay on the device and are never included in a backup.

**4**:
Due to security reasons, XDRIVE profiles have no `vless://` link and are shared as Throne JSON links only. Xray can now also optionally trust the system certificates (Basic Settings > Security), and Xray profiles without their own uTLS fingerprint now use the global one.

#### 1.4.0-beta.3

* Add Amnezia auto l-values generator
* Improve group sort
* Show profile names in connection tab
* Remove Xray forced deprecation
* Refactor traffic graph
* Add input validation
* Add multi-group autoselector support
* Introducing Headless mode **1**
* Fixes and Improvements

**1**:
Throne can now be run as a process without GUI through docker or any daemon, controlled via the [API and our command line tool](https://github.com/throneproj/Throne-api), useful for automations and environments like raspberry-pi, routers or VMs without a Desktop. Refer to the [documentation](https://throneproj.github.io/headless/thronectl/) for more details.

#### 1.4.0-beta.2

* Fix TLS/XHTTP import issues
* Improve ECH Support
* Use monospace fonts for logs
* Add real-time filter support for logs
* Improve logs scroll behavior
* Add Throne API **1**
* Fixes and Improvements

**1**:
Throne now supports remote control via API calls, which enables integrating Throne in automation scripts/Remote machines as gateway. The API uses custom encryption and wire format, so the [Throne-api](https://github.com/throneproj/Throne-api) repository allows for communication with the API either as a helper library or the `thronectl` binary.

#### 1.4.0-beta.1

* Refactor OS Proxy setup
* Refactor Global Hotkey and add KDE Wayland support
* Allow routing any level of the current domain to route rules in connection table
* Add automatic apt/aur/rpm repo releases
* Add IP Scanner **1**
* Remove hijack and redirect features
* Update sing-box and enforce go Tun stack **2**
* Add Kill switch **3**
* Fixes and Improvements

**1**:
The new IP Scanner feature allows for scanning a list of IPs for specific traits (like TLS connection establishments, or URLTest of a config), which is useful to find accessible ranges of CDNs/Warp

**2**:
The new go Tun stack of sing-box offers a significant performance boost while solving compatibility issues of other stacks, thus deprecating system/gvisor stacks

**3**:
When enabled, no traffic will be able to leave the device (except some LAN/discovery ranges) unless tunneled through throne, effectively blocking leaks. The kill switch is bound to Throne, and will be removed if you exit throne. Its primary range of effect is the gap between profile switches, core crash or accidental profile stops

#### 1.3.2

* Fix auto start on windows
* Fix DNS issue with chain through endpoints
* Fix Xray Random DNS Select
* Fix Xray Interface Bind
* Allow customizing subscription connection parameters
* Add Subscription info UI (Thanks @VindEi)
* Fixes and Improvements

#### 1.3.1

**Throne's Android client has had major rewrites to make it more compatible with the Desktop app in both logic and feature, please try the [v2.0.0 release](https://github.com/throneproj/ThroneForAndroid/releases/tag/v2.0.0) and file an issue for the problems you encounter**

* Fix Testing on Linux failing when Tun is on
* Fix DNS not being hijacked in Tun mode
* Fix Xray not inheriting interface bind
* Fix Warp UDP socket binding
* Fix Amnezia on MacOS
* Fix legacy MacOS build
* Add IPv6 defaults to private range bypass
* Deprecate Hijack feature **1**
* Add customization features to Subscription Groups **2**
* Fixes and Improvements

**1**:
Hijack and Redirect features, alongside windows System DNS feature are deprecated and will be removed in the next release.

**2**:
Groups can now have custom UA/HWID, and perform testing/filtering automatically after update.

#### 1.3.0

**Introducing our [Android client](https://github.com/throneproj/ThroneForAndroid?utm_source=gemini)! Work is ongoing to bring the Android experience up to par with the desktop Throne app. Please submit any issues to the Android repo so we can continue improving the application.**

* Fix Tun/DNS issues
* Add OTP management
* Add OpenVPN/OpenConnect support
* Add endpoints to route profiles
* Add sing-box dashboard support
* Add Hysteria Gecko obfs
* Add Snell support
* Add L3 bridge support
* Allow altering private ranges in Tun settings
* Migrate to custom JSON editor
* Add TLS Spoof support
* Update AmneziaWG
* Fix windows Extra process privilege drop
* Fix MacOS Tun DNS address
* Add RPM Packaging (Thanks @bardiakz)
* Fix URL scheme registration and allow users to opt out from it
* Add Xray finalMask support (Thanks @VindEi)
* Fix Auto selector not recovering from network outage
* Fix Global insecure not applying to configs
* Significantly optimize window process searcher
* Migrate runtime stats to the main window
* Allow directly adding domains/addresses from connections tab to routing profiles (Thanks @renkagod)
* Migrate windows installers to Inno
* Add Masque protocol support
* Improve warp generator
* Improve trusttunnel support (Thanks @chasylexus)
* Replace connections table with per-process tree table (Thanks @renkagod)
* Add diagnostics collector
* Fix MacOS Tray crash (Thanks @chasylexus)
* Auto detect local DNS on MacOS in Tun mode (Thanks @chasylexus)
* Lots of Fixes and Improvements

#### 1.3.0-beta.4

* Improve warp generator
* Improve trusttunnel support (Thanks @chasylexus)
* Replace connections table with per-process tree table (Thanks @renkagod)
* Add diagnostics collector **1**
* Fixes and Improvements

**1**:
The Golang core can now be profiled through the GUI for diagnostics purposes.

#### 1.3.0-beta.3

* Fix Auto selector not recovering from network outage
* Fix Global insecure not applying to configs
* Update sing-box
* Update Xray-core to `v26.9.9`
* Significantly optimize window process searcher
* Migrate runtime stats to the main window
* Allow directly adding domains/addresses from connections tab to routing profiles (Thanks @renkagod)
* Migrate windows installers to Inno
* Add Masque protocol support
* Fixes and Improvements

#### 1.3.0-beta.2

* Add RPM Packaging (Thanks @bardiakz)
* Update AmneziaWG
* Fix URL scheme registration and allow users to opt out from it
* Add Xray finalMask support (Thanks @VindEi)
* Rewrite subscription import logic **1**
* Lots of Fixes and Improvements

**1**:
The behavior should remain the same, with the resource usage being significantly improved

#### 1.3.0-beta.1

* Fix Tun/DNS issues **1**
* Add OTP management
* Fix Windows Installer Location
* Add OpenVPN/OpenConnect support
* Add endpoints to route profiles
* Add sing-box dashboard support
* Add Hysteria Gecko obfs
* Add snell support
* Add L3 bridge support in Linux
* Allow altering private ranges in Tun settings
* Migrate to custom JSON editor
* Add TLS Spoof support
* Update amnesia wireguard
* Add close connection support to connections table
* Fix theme/color issues across certain setups
* Fix windows Extra process privilege drop
* Fix MacOS Tun DNS address
* Fix Xray dns/loopback issues
* Lots of fixes and improvements

**1**:
Many issues regarding looped connections in Tun mode have been fixed, it is suggested to upgrade Throne before submitting any more issues regarding such defects.

#### 1.2.4

* Fix Xray profile's DNS issues
* Fix some auto selector bugs
* Fix MacOS DNS issues in Tun mode
* Fix Xray config issues on Linux in Tun mode
* Fixed and Improvements

#### 1.2.3

**This version has been re-released to fix a startup crash on Unix systems**

* Add Auto-selector **1**
* Fix windows installer behavior
* Fix Xray profiles being broken on certain windows systems
* Add multiple file selection for importing from file
* Fix Exclude private range in Tun mode
* Lots of Fixes and Improvements

**1**:
You can now create profiles that try to find a suitable set of profiles from a group and automatically choose the best one and run it, optionally you can load-balance your traffic amongst these profiles too. It can automatically detect failure and switch to other available profiles.

#### 1.2.2

* Update sing-box **1**
* Add Amnezia v3 support
* Update Xray
* Fixes and Improvements

**1**:
This should fix the tun issues on Linux.

#### 1.2.1

* Improve certain UI sections
* Re-Enable strict route on windows again, with warnings on faulty systems (Thanks @0x3mp7y)
* Fix Xray downloadSetting interface binding (Thanks @0x3mp7y)
* Re-add `auto_redirect` on Linux
* Improve subscription update
* Fix Xray core DNS issues (Thanks @x15rte)
* Fixed and Improvements

#### 1.2.0

**Throne is free and open-source, and will always remain so. If you'd like to support development, you can now do so via [GitHub Sponsors](https://github.com/sponsors/Mahdi-zarei).**

* Add remote route profile support **1**
* Add `block` and `warp-bypass` default route support
* Add Raw routing profile support
* Improve Xray support
* Add Hiddify's TLS fragment and TLS Mixed-case support
* Add traffic statistics module **2**
* Improve menus and Tool Buttons
* Show connection speed in connections tab and allow sorting by it
* Improve system tray menu
* Add Mieru protocol
* Add runtime stats widget
* Disable strict route by default **3**
* Use Google DoH as default remote DNS
* Add security view to proxy Table's Type column **4**
* Add Remove insecure configs action
* Add Linux universal installer script (Thanks @thearialume)
* Lots of Fixes and Improvements

**1**:
You can now add remote routing profiles which can be updated remotely as well, refer to [Deeplink docs](https://throneproj.github.io/advanced/deeplinks/) for more information on how to add them via Deeplinks

**2**:
This module keeps an aggregated statistics of the traffic usage grouped by config/application, and can be disabled in settings

**3**:
Strict route causes issues on certain windows environments, so it is disabled by default

**4**:
It should be enabled in the settings and is not enabled by default

#### 1.2.0-beta.7

* Disable strict route by default
* Fix Xray full config issues
* Add softPink theme
* Use Google DoH as default remote DNS
* Improve context menus
* Update deep-link schemas
* Add security view to Proxy Table
* Add `Remove Insecure configs` menu action
* Fixes and Improvements

#### 1.2.0-beta.6

* Make Full Xray configs testable
* Migrate interface binding and initial DNS resolution of Xray configs to our fork
* Fixes and Improvements

#### 1.2.0-beta.5

* Add runtime stats Widget
* Add full Xray JSON array subscription support
* Use widgets for Tray server/routing profile selection
* Fixes and Improvements

#### 1.2.0-beta.4

* Refactor context menus
* Improve Start/Stop button (Thanks @renkagod)
* Allow disabling the traffic stats feature
* Add remote route profile support **1**
* Fix sub update logic **2**
* Fix mieru Link format
* Upgrade Xray core to `v26.6.27`
* Fixes and Improvements

**1**:
Route profiles can now be remotely subscribed to, allowing a route profile that gets updated from a remote source. Adding it can be done via [Deeplinks](https://throneproj.github.io/advanced/deeplinks/) as well.

**2**:
Previously, periodic jobs would run on an interval starting from the launch time, now they behave properly and trigger once the specified interval value has passed since the last update time.

#### 1.2.0-beta.3

* Fix testing current with default routing outbound direct using the wrong outbound
* Make sniff and hijack-dns always on
* Show current speed in connections Tab
* Use Xray for reality by default and allow importing all VLESS in Xray
* Update Sing-box to `v1.13.14`
* System Tray menu improvements (Thanks @renkagod)
* Add Mieru protocol support
* Fixes and Improvements

#### 1.2.0-beta.2

* Update Xray core And Improve its Tun Handling
* Add Hiddify's TLS fragment and TLS Mixed-case
* Add traffic statistics module **1**
* Add Profile start/stop button **2**
* Add Xray config validation
* Fixes and Improvements

**1**:
Aggregates and summarizes the traffic used by configs/apps over the last 90 days for better insight into one's usage

**2**:
The top toolbar has been changed to simplify operations and add room for future features

#### 1.2.0-beta.1

* Allow generating warp config as Wiregaurd profile
* Improve route profile import/export And add deeplink support for it
* Add block and warp-bypass routing profile default outbounds **1**
* Disable `auto_redirect` and fix Tun Exclude subnets
* Add raw routing profile support **2**
* Fixes and Improvements

**1**:
warp-bypass will allow to customize what goes through warp and what uses the proxy directly. Works the same as proxy if warp is not enabled

**2**:
You can write your own JSON routing section which will be used as the entire `route` section of sing-box, allowing for custom rule-sets and more control over the routing logic for advanced users

#### 1.1.6

* Fix system proxy
* Use polling mode for windows process searcher
* Improve Loopback detection rules
* Fix some Xray fields being registered with wrong type
* Minor fixes and improvements

#### 1.1.5

* Improve font handling
* Fix symlink issues on windows
* Improve proxy list refresh
* Fix MacOS database storage location
* Extend XHTTP settings support (Thanks @Katze-942)
* Improve Xray traffic handling (Thanks @0x3mp7y)
* Add deeplink support **1**
* Added Amenzia Wireguard support again **2**
* Fix wireguard start issues
* Add Old Nekoray Themes **3**
* Update Xray allow insecure handling
* Update Sing-box to v1.13.13
* Fix Extra core traffic loop
* Fixes and Improvements

**1**:
Currently only adding subscriptions is supported, but we plan to extend its capabilities

**2**:
Amenzia wireguard has now been readded, and it supports the version 2 schematics

**3**:
FlatGray, LightBlue and BlackSoft themes have been readded

#### 1.1.4

* Fix slow startup on Linux
* Fix core parent check not following symlinks
* Fix ram disk installation and core parent check incompatibility
* Fix Chain config build
* Fix traffic looper and chain compatibility issues
* Other Fixes and Improvements

#### 1.1.3

* Add ICMP network to routing profile
* Allow disabling Mixed inbound
* Fix windows installer permission handling
* Make windows installer universal
* Add chain support for Xray
* Disable system proxy on profile stop
* Add ECH server name
* Allow chaining Extra core profiles (only as the last hop)
* Route extra/xray core dns to direct dns to avoid loopback
* Add Xray custom outbound/custom full config
* Allow chaining custom outbound/custom Xray outbound/custom Xray configs
* Add support for Xray json importing
* Add `bind_interface`, `inet_bind_ipv4/6` options
* Add direct outound **1**
* Add option to restart profile on system proxy disable
* Add backup and restore capability
* Security enhancements **2**
* Add log auto scroll support (Thanks @alpatovdanila)
* Force clear system proxy on exit (Thanks @4RH1T3CT0R7)
* Add XHTTP Xpadding options (Thanks @Yulinanami)
* Update Qt (6.11.1), Golang (1.25.9), Sing-box (1.13.12) And Xray (26.3.27)
* Lots of fixes and Improvements

**1**:
Its main use is to bind to non-default interfaces (Corporate OpenVPN etc) when using Tun mode

**2**:
The core is now strictly required to be in the same directory as the GUI executable, and the name of the GUI executable should also not be changed. Also the core may only be started by the GUI executable, communicates with the GUI via unix socket/named pipes and runs Extra cores as unprivileged processes.

#### 1.1.2

* Improve column resizing
* Added new Protocols: Naive, Juicity, ShadowTLS  and TrustTunnel
* Use Task scheduler for windows auto start on startup **1**
* Show current profile's Country
* Allow disabling DNS routing
* Fix MacOS Tray and Tray's context menu bugs (thanks @AliKarami)
* Add bypass action and ICMP reply reject in routing
* Redesign routing profile advanced UI
* Add wifi ssid/bssid options to routing rules
* Add test progress indicator
* Add support for filtering profiles by port
* Add inbound authorization support
* Fix active profile being stopped by default on sub update
* Lots of fixes and improvements

**1**:
Instead of registry, now we use task scheduler to make throne start on startup. Creating a task requires UAC approval, and will start Throne as admin if it was running as admin before without a need for UAC approval on every start (unless you configure Throne to start as normal user in the security settings). Note that if you had auto startup enabled, you will be prompted to approve the task creation on starting this version of Throne, this is to migrate the old startup method to the new one.

#### 1.1.1

* Add HTTP(S) Proxy import support
* Fix subscription update ignoring profile names
* Fix MacOS tun error
* Fix Linux systemd-dns deadlock
* Fixes and Improvements

#### 1.1.0

**IMPORTANT: This version's database is not compatible with any previously released version and you MUST start from a clean installation and migrate your data by hand (import/export and manual setting configuration). By upgrading in-place, you will LOSE ALL YOUR CONFIGURATION or, depending on whether you are on a beta version, crash on startup**

* Added Xray Vless **1**
* Add custom hwid parameters (Thanks @hgx100)
* Change app icon in taskbar
* Migrate to SQLite **2**
* Add auto clear unavailable profiles to group setting
* Make simple rules index adjustable
* Add Outgoing IP Test **3**
* Improve Profile Table Columns customization options
* Add log filtering **4**
* Removed Amenzia wireguard support **5**
* Add warp gen/chain support **6**
* Upgrade sing-box to `v1.13.2` **7**
* Lots of Fixes and Improvements

**1**:
Xray core is now supported for VLESS configs. Note that not all Transports are supported and that you cannot switch between the Cores. You can however, customize when Xray core is used when importing VLESS profiles from the settings.

**2**:
This improves Throne's performance and resource usage when having lots of profiles. The current database system is not compatible with the previous one, and you have to migrate your data by hand (via import/export).

**3**:
Determines the profile's outbound IP, country and availability.

**4**:
Logs can now be filtered with granular control.

**5**:
Due to poor Amenzia wireguard documentation, we can no longer support it.

**6**:
Warp configs can now be generated, and set to be automatically chained as the egress route for the connections.

**7**:
Not all features added in sing-box are supported yet, but they are all planned for future releases, so please do not open feature requests regarding that.

#### 1.1.0-beta.3

**Important: We have migrated to SQLite for managing Throne's database. The versions below 1.1.0-beta.2 are not compatible with this version onwards and you have to migrate your data manually.**

* Fix multiple bugs related to operating massive profile counts
* Fix core-gui connection multiplexing
* Add log filtering **1**
* Improve systemd-resolved detection
* Lots of fixes and Improvements

**1**:
The logs can now be filtered with granular control

#### 1.1.0-beta.2

**Important: We have migrated to SQLite for managing Throne's database. The versions below 1.1.0-beta.2 are not compatible with this version onwards and you have to migrate your data manually.**

* Fix parsing Xray links
* Improve Throne's crash dumps **1**
* Force reset the Core on Close hang-ups
* Fix country test
* Fix Xray access logs
* Change app icon in taskbar
* Add default shortcuts
* Migrate to SQLite **2**
* Add auto clear unavailable profiles to group setting **3**
* Make simple rules index adjustable
* Add an option to skip confirmation on removing profiles
* Add Outgoing IP Test **4**
* Make Test column configurable **5**
* Allow for more granular column width control **6**
* Add an option to decide when to use Xray core when importing
* Update Qt and Golang
* Fixes and Improvements

**1**:
The crash dumps are now more readable, and can be more efficiently used for finding root causes of the crashes.

**2**:
This change makes Throne's memory usage independent of the count of profiles and resolves UI Lags when working with too many profiles.

**3**:
Enabling it will remove the unavailable profiles after a URL test has finished.

**4**:
This test can determine the outgoing IP of your configuration, along its country of origin.

**5**:
You can now choose which test data to show on the column, and how to sort according to this column.

**6**:
Column widths of the profile table are now always adjustable, and you can use the Group's context menu to refresh their widths to the default ones. Given that the content of the columns may change, you may have to refresh the widths after testing/using profiles to adjust the Test/Traffic column's widths.

#### 1.0.13

* Fix Hysteria/TUIC link import
* Hide dock icon on MacOS
* Update sing-box to `v1.12.14`
* Fix some transport config generation edge cases
* Add custom hwid parameters (Thanks @hgx100)
* Fix front proxy
* Fix Linux systemd-resolved DNS
* Fix proxy usage on http requests
* Fix orphan profiles not being deleted
* Fix crash
* Fixes and Improvements

#### 1.1.0-beta.1

* Fix Hysteria/TUIC link import
* Added Xray Vless **1**
* Hide dock icon on MacOS
* Update sing-box to dev-next branch **2**
* Fix some transport config generation edge cases
* Add custom hwid parameters (Thanks @hgx100)
* Fix front proxy
* Fix Linux systemd-resolved DNS
* Fix proxy usage on http requests
* Fix orphan profiles not being deleted
* Fixes and Improvements

**1**:
Xray core is now embedded in the core, and is used for the newly added `Vless (Xray)` config. Note that the xhttp configs from previous versions are going to break on updating to this version and you have to re-import them to be able to use them

**2**:
Due to some dependency issues, we have upgraded sing-box to dev-next (alpha version)

#### 1.0.12

* Fix XHTTP extra parameters parsing
* Improve Clash(Meta/mihomo) subscription support
* Support SIP008 format subscription
* Minor other fixes

#### 1.0.11

* Fix process names not being captured
* Fix chain using reverse order
* Fix VLESS profile edit breaking the config
* Fix reset core hanging the app

#### 1.0.10

**This is a follow-up release to fix the issues in the 1.0.9 version**

**This version has been re-released to fix a bug with shadowsocks plugins**

* Fixed various bugs related to config parsing **1**
* Fix brutal config gen
* Minor other fixes

**1**:
The fixes will make migrating from 1.0.8 to work properly, but they are not going to fix configs broken in the 1.0.9 release. It is suggested to migrate your data from the 1.0.8 version (copy the config folder to 1.0.10 version folder).

#### 1.0.9

**This update should be considered experimental, and it is highly suggested to keep the older version as a backup**

**It is kindly requested from users that are willing to test and report issues to use this version so that we can refine it for the later versions**

* Refactor and Migrate the internal structures **1**
* Save window size/position
* Add advanced connection options **2**
* Add experimental xhttp support **3**
* Return custom icon for Tray **4**
* Fixes and Improvements

**1**:
We have refactored the internal structure we use for saving profiles. Some bugs are to be expected, so please submit issues with complete information regarding the bugs you see.

**2**:
You can now configure ECH, Dial fields and other TLS security options from the UI. Note that some features are not yet supported in the sing-box version we use and are disabled for now.

**3**:
We are planning to add a more comprehensive Xray outbound support to Throne in the upcoming releases, and the format and UI for such outbounds may change, so such options are not guaranteed to remain functional on the upcoming releases and may need to manual re-importing.

**4**:
You can now choose a square-dimensioned PNG file as Icon for each state of the app in the Tray, you can also refer to the [Iconsets](https://github.com/throneproj/Iconsets) repo to download or submit Iconsets for Throne.

#### 1.0.8

* Fix Darwin Tun mode DNS Leak
* Add country test
* Fix windows size not being remembered
* Fix adblocker not working
* Fix and Improve system proxy in various Linux desktop platforms
* Add debian-system-qt build **1**
* Update sing-box to `v1.12.12`
* Add local DNS override **2**
* Fixes and Improvements

**1**:
This release does not pack its own libraries, and uses the system provided ones instead. This is particularly useful for users who have issues with the packed libraries.

**2**:
The setting has been moved to DNS settings, and will have wider effects when local DNS cannot work.

#### 1.0.7

* Readd `ctrl+f` search functionality with improvements
* Improve emoji support
* Fix hotkey capture
* Add custom shortcut settings **1**
* Fix MacOS admin check
* Make timeout configurable for url/speed test
* Add profile's country emoji to test results after speedtest
* Add Wireguard config file format support
* Support dropping text/image/files to the app for importing
* Add import from file option
* Update sing-box to `v1.12.10`
* Update Qt to `6.10.0`
* Build windows x64 with OpenSSL instead of Schannel
* Lots of fixes and improvements

**1**:
Most of menu options now do not have a default shortcut and instead, can have their shortcut configured through the hotkey settings.

#### 1.0.7-beta.1

* Readd `ctrl+f` search functionality
* Improve emoji support
* Fix hotkey capture
* Add custom shortcut settings **1**
* Fix MacOS admin check
* Make timeout configurable for url/speed test
* Add profile's country emoji to test results after speedtest
* Add Wireguard config file format support
* Support dropping text/image/files to the app for importing
* Add import from file option
* Update sing-box to `v1.12.9`
* Lots of fixes and improvements

**1**:
Most of menu options now do not have a default shortcut and instead, can have their shortcut configured through the hotkey settings.

#### 1.0.6

* Update Sing-box to `v1.12.8`
* Add Hysteria1 port hopping
* Add `windows-arm64` build for Windows on Arm
* Add `macoslegacy-amd64` build for Catalina(10.15) or Big Sur(11) on Intel-based Mac
* Add HWID to HTTP headers when requesting subscription (Thanks @0-Kutya-0)
* Lots of Fixes and Improvements

#### 1.0.5

**This is a hotfix to version `1.0.4`**

* Fix thread deadlocks
* Fix config generation with `Enable Tun Routing`

#### 1.0.4

* Remember installation path in installer
* Fix MacOS event handling
* Update Sing-box to `v1.12.4`
* Fix loopback addresses not being accessible in Tun mode
* Persist Tun status across runs
* Lots of Fixes and Improvements

#### 1.0.2

* Migrate to split rulesets
* Add an option to enable beta updates
* Fix Linux Tun conflict with systemd-resolved
* Add AdBlock routing profiles
* Lots of Fixes and Improvements

#### 1.0.2-beta.6

* Fixes and Improvements

#### 1.0.2-beta.5

* Auto-mapping old rule-set name
* Add more mirrors
* Fixes and Improvements

#### 1.0.2-beta.4

* Add local rule-set cache **1**

**1**:
Local rule-set cache stores in `config/cache.db`

#### 1.0.2-beta.3

**~Important: Due to changes in rule sets, the rule-set name was changed. Route profiles are not compatible with old versions.~**

**~Please delete the old build-in route profiles. Download new route profiles. If you are using custom route profile, you have to edit your profile. Change *_IP to geoip-* and *_SITE to geosite-*.~**
* Fix bugs in rulesets configurations

#### 1.0.2-beta.2

* Fix crash

#### 1.0.2-beta.1

* Migrate to remote ruleset repo **1**

**1**:
Geo assets are no longer generated and kept locally, and are now listed and downloaded remotely, report any problems you may encounter

#### 1.0.1

* Fix updater again **1**
* Fix core start signal
* Improve auto complete dropdown
* Update sing-box to `v1.12.1`
* Add `TLS Fragment` and `TLS Record Fragment` support
* Add Throne to RPM package
* Add Mozilla cert store support
* Add `AnyTLS` support
* Add `Tailscale` support
* Update go to `1.25.0`
* Fixes and Improvements

**1**:
You will not be able to use the updater to update to this version, but it will work for the next releases

#### 1.0.0

**The project has been renamed to `Throne`, You cannot use the in-app updater to update to this one. To update, extract the contents of the zip files, and copy the config folder from `nekoray` and paste it besides the `Throne` binary**

* Improve windows installer
* Add Linux arm build
* Merge legacy windows builds
* Fix default outbound not being saved
* Implement disable Tray option (Thanks @IAGrig)
* Update sing-box to v1.11.15
* Add support for remote rulesets
* Make the built-in profiles downloadable **1**
* Improve operations on big groups
* Hide the Update button when updater is not present
* Fix Linux Tun mode incompatibility with `systemd-resolved`
* Fix MacOS Tun name conflict
* Fix windows set proxy not working
* Add Amenzia Wireguard support **2**
* Add an option to Reset assets
* Add automatic Reset Assets scheduler
* Add an option to Randomize the listen port
* Migrate to `protorpc`
* Fixes and Improvements

**1**:
 The built-in profiles are no longer included by default, and can now be downloaded as needed.

**2**:
The amenzia protocol is a temporary and weak obfuscation method for wireguard and lacks the technical unrecognizability of methods like `swgp` and has been solely added due to user requests. It has been cherry-picked from Lantern's Implementation and any bugs related to it will not be addressed on our end.

#### 1.0.0-beta.7

* Add an option to Reset assets
* Add automatic Reset Assets scheduler
* Add an option to Randomize the listen port
* Fixes and Improvements

#### 1.0.0-beta.6

* Fix MacOS Tun name conflict
* Redesign Icons (Thanks @xmha97)
* Fix windows set proxy not working
* Add Amenzia Wireguard support **1**
* Fixes and Improvements

**1**:
The amenzia protocol is a temporary and weak obfuscation method for wireguard and lacks the technical unrecognizability of methods like `swgp` and has been solely added due to user requests. It has been cherry-picked from Lantern's Implementation and any bugs related to it will not be addressed on our end.

#### 1.0.0-beta.5

* Improve operations on big groups
* Use `dhcp://auto` for default direct dns on Linux/MacOS
* Hide the Update button when updater is not present
* Fixes and Improvements

#### 1.0.0-beta.4

* Fix Tun mode being broken after shutdown
* Fix route rules being generated incorrectly
* Fixes and improvements

#### 1.0.0-beta.3

* Fix updater again
* Improve windows installer
* Enhance app icon
* Add support for remote rulesets
* Make the built-in profiles downloadable **1**
* Fixes and Improvements

**1**:
The built-in profiles are no longer included by default, and can now be downloaded as needed.

#### 1.0.0-beta.2

* Fix profile order not being saved
* Change app icon
* Fix deb package's icon
* Fixes and Improvements

#### 1.0.0-beta.1

**The project has been renamed to `Throne`, You cannot use the in-app updater to update to this one. To update, extract the contents of the zip files, and copy the config folder from nekoray and paste it besides the `Throne` binary**

* Improve windows installer
* Fix traffic not being saved on exit
* Fix drag and drop in profiles
* Fix updater
* Add Linux arm build
* Merge legacy windows builds
* Fix default outbound not being saved
* Implement disable Tray option (Thanks @IAGrig)
* Migrate to simple protobuf
* Revert Qt back to 6.9.0
* Update sing-box to v1.11.15
* Fixes and improvements
