package app

import (
	"io"
	"log"
	"strings"
	"testing"
	"time"
)

func TestGMAttributeDispatch(t *testing.T) {
	_, v, send := gmFixture(t)
	a := &v.login.State
	for _, tc := range []struct {
		name  string
		field *int32
	}{
		{"vital", &a.Vital}, {"str", &a.Str}, {"tgh", &a.Tough}, {"quick", &a.Quick}, {"magic", &a.Magic}, {"stamina", &a.Power}, {"dex", &a.Dex}, {"int", &a.Intelligence},
	} {
		if got := send("[" + tc.name + " 100]"); !strings.HasPrefix(got, "aPc ") || *tc.field != 100 {
			t.Fatal(tc.name, got, *tc.field)
		}
	}
	for _, name := range []string{"hp", "fp"} {
		if got := send("[" + name + " -1]"); !strings.HasSuffix(got, textPacket("Zd", name+" set to 0.")) {
			t.Fatal(name, got)
		}
	}
	if got := send("[fame 23]"); a.Fame != 23 || !strings.Contains(got, textPacket("Zd", "fame = 23")) {
		t.Fatal(got)
	}
	if got := send("[checktitle]"); got != "" {
		t.Fatal(got)
	}
	if got := send("[delGuild 123]"); got != textPacket("Zd", "GM command failed: guild not found.") {
		t.Fatal(got)
	}
}

func TestGMAnnouncementDelivery(t *testing.T) {
	s, clients := visibilityServer(t)
	p := s.links[0]
	v := s.observer(p)
	v.login.State.Debugger = 1
	var audit strings.Builder
	s.cfg.events = eventLog{logger: log.New(&audit, "", 0)}
	for _, arg := range []string{"", "bad\nmsg", strings.Repeat("x", 201)} {
		if out, _ := s.gmCommand(p, v, request{}, "announce "+arg); out != textPacket("Zd", "GM command failed: invalid announcement.") {
			t.Fatal(out)
		}
	}
	msg := "地图 | 维护"
	if out, _ := s.gmCommand(p, v, request{}, "announce "+msg); out != textPacket("Zd", "Announcement queued for 10 players. Failed: 0.") {
		t.Fatal(out)
	}
	for i := 0; i < 10; i++ {
		want := textPacket("Zd", msg)
		buf := make([]byte, len(want))
		clients[i].SetReadDeadline(time.Now().Add(2 * time.Second))
		if _, err := io.ReadFull(clients[i], buf); err != nil || string(buf) != want {
			t.Fatal(i, string(buf), err)
		}
	}
	if !strings.Contains(audit.String(), "account=\"a\"") || !strings.Contains(audit.String(), "queued=10 failed=0\" result=\"ok\"") {
		t.Fatal(audit.String())
	}
}

func TestGMGroupWarpAliases(t *testing.T) {
	s, v, send := gmFixture(t)
	v.login.State.Dir = 2
	leader, peer := s.observer(s.links[1]), s.observer(s.links[2])
	leader.walk.members[0] = s.links[2].entry.ID
	peer.walk.follower = true
	peer.walk.battle = true
	if got := send("[warpusergroup b 0 1 41 30]"); got != textPacket("Zd", "GM command failed: party member state prevents warp.") || leader.login.State.X != 51 {
		t.Fatal(got)
	}
	peer.walk.battle = false
	for _, cmd := range []string{"warpusergroup b 0 1 41 30", "warpplayergroup b 0 1 41 30"} {
		if got := send("[" + cmd + "]"); got != textPacket("Zd", "Warped 2 party members.") || leader.login.State.X != 41 || peer.login.State.X != 41 {
			t.Fatal(cmd, got)
		}
	}
	if got := send("[warpplayer b 0 1 45 30]"); got != textPacket("Zd", "GM command completed.") || leader.login.State.X != 45 || peer.login.State.X != 41 {
		t.Fatal(got)
	}
}

func TestGMQueryDispatch(t *testing.T) {
	s, v, send := gmFixture(t)
	a := &v.login.State
	v.trial, a.Recipes[63], a.DataPlaceNumber, a.MaxPoolPetHaveLimit, a.OriginalImageNumber = 5, 4, 3, 2, 1
	for cmd, want := range map[string]string{
		"showVersion":  gmChat("Ver.P3_008.1 (2005/03/31)", 0),
		"trialflg":     textPacket("Zd", "TrialFlg = 5"),
		"checkrecipe":  gmChat("Recipe = 4", 4),
		"checkdpnum":   gmChat("DataPlaceNumber = 3", 4),
		"checkmaxpphl": gmChat("MaxPoolPetHaveLimit = 2", 4),
		"checkoinum":   gmChat("OriginalImageNumber = 1", 4),
	} {
		if got := send("[" + cmd + "]"); got != want || send("["+cmd+" x]") != textPacket("Zd", gmUnknown) {
			t.Fatal(cmd, got)
		}
	}
	if got := send("[infobattle]"); strings.Count(got, "zdr ") != 3 || !strings.Contains(got, "NowTime=100") {
		t.Fatal(got)
	}
	s.cfg.messages[608], s.cfg.messages[611] = "on %d", "set %d"
	if send("[setnowflg 33]") != textPacket("Zd", "on 33") || send("[checknowflg 33]") != textPacket("Zd", "set 33") || a.CurrentEvents[1] != 2 || a.EndEvents[1] != 0 {
		t.Fatal("flags")
	}
	v.walk.battle = true
	if send("[battlewatch]") != "" || send("[ringwatch]") != "" || v.ringWatch {
		t.Fatal("watch in battle")
	}
}
