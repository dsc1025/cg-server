package app

import (
	"strings"
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/session"
)

func TestGMSwitches(t *testing.T) {
	s, v, send := gmFixture(t)
	a := &v.login.State
	a.OtherFlags, a.DataFlags1 = 8, 16
	s.cfg.messages[621], s.cfg.messages[622] = "set %s", "get %s"
	for _, tc := range [][2]string{
		{"fastnet", "get OFF"}, {"fastnet TRUE", "set ON"}, {"fastnet", "get ON"}, {"fastnet 0", "set OFF"},
		{"debug 1", "Debug ON"}, {"debug off", "Debug OFF"}, {"battlemsg", "Battle messages disabled."}, {"battlemsg on", "Battle messages enabled."}, {"battlemsg ON", "Battle messages enabled."}, {"battlemsg onoff", "Battle messages disabled."},
		{"rescue now", "Rescue bonus: 15%"}, {"rescue -3", "Rescue bonus: 0%"}, {"rescue 2147483648", "Rescue bonus: 2147483647%"}, {"rescue +45x", "Rescue bonus: 45%"}, {"rescue now", "Rescue bonus: 45%"},
	} {
		if got := send("[" + tc[0] + "]"); got != textPacket("Zd", tc[1]) {
			t.Fatal(tc, got)
		}
		if tc[0] == "debug 1" && a.OtherFlags != 9 {
			t.Fatal("debug")
		}
	}
	if a.Debugger != 1 || a.OtherFlags != 8 || a.DataFlags1 != 16 || s.battleRules().RescuePercent != 45 {
		t.Fatal("flags")
	}
}

func TestGMMacroPolicy(t *testing.T) {
	s, v, send := gmFixture(t)
	report := reports(&s.policy, "", nil)["client_report"]
	e := s.links[1].entry
	e.Flags &^= 1
	q := request{entry: e, fields: []string{"PGXE", "1"}}
	send("[macrocheck off]")
	report(q)
	if e.Closing {
		t.Fatal("unexpected kick")
	}
	send("[macrocheck On]")
	report(q)
	if !e.Closing {
		t.Fatal("stale policy")
	}
	if got := send("[macroconfig 10 5]"); got != textPacket("Zd", "Macro point list: 10, match count: 5") {
		t.Fatal(got)
	}
	for _, args := range []string{"9 5", "10 4", "10 5 6", "-1 5"} {
		if got := send("[macroconfig " + args + "]"); !strings.Contains(got, "ERROR") {
			t.Fatal(got)
		}
	}
	if got := s.entryTail(s.links[0], v, resource.Location{Floor: 1}, time.Unix(100, 0)); !strings.Contains(got, Numbers("tq", 10, 5)) {
		t.Fatal(got)
	}
}

func TestGMSimpleLogout(t *testing.T) {
	s, v, send := gmFixture(t)
	s.cfg.messages[616], s.cfg.messages[617] = "returned", "denied"
	v.login.State.GuildID = -1
	if got := send("[simplelogout]"); got != textPacket("Zd", "denied") {
		t.Fatal(got)
	}
	s.cfg.data.Travel.Points = resource.LoginPoints{-1: {{0, 1, 45, 34}}}
	s.loginGate.daily = &character.Timers{MaxHours: 6}
	s.itemRoll = func(lo, hi int) int { return lo }
	s.loginGate.save = func(id session.ID) bool { return id == s.links[0].entry.ID }
	if got := send("[simplelogout]"); got != textPacket("Zd", "returned") || v.login.State.X != 45 || v.login.State.Y != 34 {
		t.Fatal(got)
	}
}
