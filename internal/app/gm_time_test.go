package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/game"
	"testing"
	"time"
)

func TestGMTime(t *testing.T) {
	s, v, send := gmFixture(t)
	a := &v.login.State
	s.cfg.primary = config.Primary{"fameoneday": "100", "famemaxday": "3"}
	if got := send("[luck 12]"); got != maskedNumbers("aPc", 0x200000, v.login.Status.Modifiers[2])+gmChat("Luck=5 ", 4) || a.Luck != 5 || a.LastTimeSetLuck != 100 {
		t.Fatal(got, a.Luck)
	}
	send("[luck -4]")
	if a.Luck != 1 {
		t.Fatal(a.Luck)
	}
	a.Fame = 111
	if got := send("[getfame 999]"); got != gmChat("FameGetValue=300 ", 4) || a.FameGetValue != 300 || a.Fame != 111 {
		t.Fatal(got)
	}
	s.cfg.messages[1851], s.cfg.messages[1852] = "off", "on"
	s.guildTimeActive = false
	if send("[activetime]") != textPacket("Zd", "on") || send("[activetime]") != textPacket("Zd", "off") {
		t.Fatal("guild clock")
	}
	a.FeverHaveTime = 0
	check := func(cmd, want string) {
		t.Helper()
		if got := send("[" + cmd + "]"); got != want {
			t.Fatal(cmd, got, want)
		}
	}
	zd := func(msg string) string { return textPacket("Zd", msg) }
	check("feverstart", zd("Fever stopped. Remaining 0:00:00. cannot start"))
	check("feverhavetime 5000", zd("Fever time 1:00:00."))
	check("feverstart", Numbers("MTg", 3600, 1)+zd("Fever active. Remaining 1:00:00. ok"))
	check("feverstart", zd("Fever active. Remaining 1:00:00. already active"))
	check("feverhavetime 30", zd("Fever active. Fever time 1:00:00."))
	v.timers.Fever = 161
	check("feverstop", Numbers("MTg", 61, 0)+zd("Fever stopped. Remaining 0:01:01. ok"))
	check("feverstop", zd("Fever stopped. Remaining 0:01:01. already stopped"))
	v.walk.battle = true
	check("feverstart", zd("Fever active. Remaining 0:01:01. ok"))
	v.timers.Fever = 99
	check("feverhavetime", zd("Fever time 0:00:00."))
	check("feverhavetime -1", zd("Fever time 0:00:00."))
	check("feverhavetime 2147483648", zd("GM command failed: invalid seconds or fever configuration."))
}
func TestGMGameClock(t *testing.T) {
	s, v, send := gmFixture(t)
	for _, tc := range []struct {
		cmd    string
		offset int64
	}{{"day", 86400}, {"hour -1", 82800}, {"min 0", 82860}, {"-10", 82850}, {"now", 0}} {
		want := fmt.Sprintf("ADJTIME = %d  %s", tc.offset, time.Unix(100+tc.offset, 0).Format("2006-01-02 15:04:05"))
		if got := send("[adjusttime " + tc.cmd + "]"); got != textPacket("Zd", want) {
			t.Fatal(tc, got, want)
		}
	}
	for _, cmd := range []string{"day 999999", "-101", "now 2", "hour x"} {
		if send("[adjusttime "+cmd+"]") != textPacket("Zd", "GM command failed: invalid time adjustment.") || s.gameOffset != 0 {
			t.Fatal(cmd)
		}
	}
	p := s.links[0]
	wall := time.Unix(500, 0)
	var times []time.Time
	record := func(q request) (outcome, []byte) { times = append(times, q.now); return handled, nil }
	r := router{handlers: map[string]handler{"client_clock": record, "chat": record}}
	loop, err := game.NewLoop(wall, 0, map[game.Phase]game.Step{game.Connections: func(tick game.Tick) error {
		for _, line := range []string{"DE 0 \n", "uSr 0 0 hi 0 0 0 \n"} {
			r.routeAt(p.entry, v.lock.Key, []byte(line), tick.Wall, tick.Game)
		}
		return nil
	}})
	if err != nil {
		t.Fatal(err)
	}
	loop.SetOffset(time.Hour)
	if err := loop.Step(wall); err != nil || len(times) != 2 || times[0] != wall || times[1] != wall.Add(time.Hour) {
		t.Fatal(err, times)
	}
}
