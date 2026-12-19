package app

import (
	"github.com/dsc1025/cg-server/internal/protocol"
	"log"
	"strings"
	"testing"
	"time"
)

func gmFixture(t *testing.T) (*server, *player, func(string) string) {
	t.Helper()
	s, v, _ := cardFixture(t, "")
	v.login.State.Debugger = 1
	p := s.links[0]
	r := router{handlers: map[string]handler{"chat": s.receiveChat}}
	return s, v, func(text string) string {
		t.Helper()
		a := v.login.State
		line := "uSr " + protocol.Number(a.X) + " " + protocol.Number(a.Y) + " " + protocol.Escape("P|"+prepared(text, 254)) + " 1 3 0 \n"
		result, reply := r.route(p.entry, p.owner, []byte(line), time.Unix(100, 0))
		if result != handled {
			t.Fatal(result, text)
		}
		return string(reply)
	}
}

func TestGMChatAuthorization(t *testing.T) {
	s, v, send := gmFixture(t)
	var audit strings.Builder
	s.cfg.events = eventLog{logger: log.New(&audit, "", 0)}
	a := &v.login.State
	a.Debugger = 0
	for _, text := range []string{"hello | a,b", "[ordinary words]", "[Help]"} {
		want := chatPacket(int32(v.presence.Object.Number()), "P|"+prepared(a.Name+": "+text, 253), 0, 0)
		if got := send(text); got != want {
			t.Fatal(text, got)
		}
	}
	for _, cmd := range []string{"[help]", "[gold 100]", "[nullpo]", "[killuser b]", "[warp 0 2 4 5]"} {
		if out := send(cmd); out != textPacket("Zd", "GM command denied.") || a.Gold != 0 || a.Floor != 1 || s.links[1].entry.Closing {
			t.Fatal(cmd, out)
		}
	}
	a.Debugger = 1
	if send("[nullpo]") != "" || send("[checkfame]") != "" || send("[missing secret123]") != textPacket("Zd", gmUnknown) {
		t.Fatal("unknown or silent command")
	}
	if send("[help gold]") == textPacket("Zd", gmUnknown) || !strings.HasPrefix(send("[sysinfo]"), "Zd Online") {
		t.Fatal("help or sysinfo")
	}
	if strings.Contains(audit.String(), "secret123") || !strings.Contains(audit.String(), "command=gold") || !strings.Contains(audit.String(), "denied") {
		t.Fatal(audit.String())
	}
}

func TestGMCommandCoverage(t *testing.T) {
	_, v, send := gmFixture(t)
	seen := make(map[string]bool)
	var enabled []string
	for _, command := range gmCommands {
		if seen[command.name] {
			t.Fatal("duplicate", command.name)
		}
		seen[command.name] = true
		v.login.State.Debugger = 0
		if got := send("[" + command.name + "]"); got != textPacket("Zd", "GM command denied.") {
			t.Fatal("ordinary role", command.name, got)
		}
		v.login.State.Debugger = 1
		help := send("[help " + command.name + "]")
		if command.run == nil {
			if help != textPacket("Zd", gmUnknown) || send("["+command.name+"]") != textPacket("Zd", gmUnknown) {
				t.Fatal("unavailable command", command.name)
			}
			continue
		}
		if command.usage == "" || help != textPacket("Zd", command.usage) {
			t.Fatal("command usage", command.name, help)
		}
		enabled = append(enabled, command.name)
	}
	if len(seen) != 206 || len(enabled) != 71 || seen["logclose"] || seen["doluafile"] {
		t.Fatal(len(seen), len(enabled))
	}
	var lines []string
	for _, line := range strings.Split(strings.TrimSuffix(send("[help]"), "\n"), "\n") {
		fields := protocol.Fields(line, false)
		part := protocol.Unescape(protocol.Field(fields, 1))
		if fields[0] != "Zd" || len(part) >= 384 {
			t.Fatal(line)
		}
		lines = append(lines, part)
	}
	if strings.Join(lines, " ") != "GM commands: "+strings.Join(enabled, " ") {
		t.Fatal(lines)
	}
}

func TestGMValues(t *testing.T) {
	s, v, send := gmFixture(t)
	a := &v.login.State
	for _, cmd := range []string{"[level 0]", "[level 131]", "[lvup -1]", "[exp 2147483648]", "[setinjury 101]", "[setpenalty 6]", "[gold]", "[quick 1 2]"} {
		if out := send(cmd); !strings.HasPrefix(out, "Zd GM\\Scommand\\Sfailed") {
			t.Fatal(cmd, out)
		}
	}
	if a.Level != 10 || a.LevelUpPoint != 0 || a.Exp != 0 || a.Injury != 0 || a.Penalty != 0 {
		t.Fatal("rejected values committed")
	}
	send("[level 21]")
	send("[exp 345]")
	send("[lvup 14]")
	send("[gold 10001]")
	send("[dp -10]")
	if a.Level != 21 || a.Exp != 345 || a.LevelUpPoint != 14 || a.Gold != 10000 || a.DuelPoint != -10 {
		t.Fatal(a.Level, a.Exp, a.LevelUpPoint, a.Gold, a.DuelPoint)
	}
	s.cfg.messages[606], s.cfg.messages[609], s.cfg.messages[605] = "on %d", "yes %d", "off %d"
	if send("[setendflg 1023]") != textPacket("Zd", "on 1023") || send("[checkendflg 1023]") != textPacket("Zd", "yes 1023") ||
		a.EndEvents[31] != -2147483648 || send("[setendflg 1023]") != textPacket("Zd", "off 1023") || a.EndEvents[31] != 0 {
		t.Fatal("flag boundary")
	}
}

func TestGMTargets(t *testing.T) {
	s, v, send := gmFixture(t)
	v.login.State.Dir = 2
	if send("[finduser b]") != send("[usersearch b]") || send("[killuser a]") != textPacket("Zd", "GM command failed: self disconnect rejected.") {
		t.Fatal("account resolution")
	}
	if send("[killplayer b]") != textPacket("Zd", "GM command failed: named player not in front.") {
		t.Fatal("facing range")
	}
	if out := send("[warpuser b 0 1 41 30]"); out != textPacket("Zd", "GM command completed.") {
		t.Fatal(out)
	}
	if out := send("[killplayer b]"); out != textPacket("Zd", "GM disconnect requested.") || !s.links[1].entry.Closing {
		t.Fatal(out)
	}
	if send("[finduser b]") != textPacket("Zd", "GM command failed: account not online.") {
		t.Fatal("stale target")
	}
	if out := send("[shortwarp -41 0]"); out != textPacket("Zd", "GM command failed: destination outside map.") || v.login.State.X != 40 {
		t.Fatal(out)
	}
}
