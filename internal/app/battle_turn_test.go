package app

import (
	"github.com/dsc1025/cg-server/internal/resource"
	"io"
	"testing"
	"time"
)

func TestBattleTurnDelivery(t *testing.T) {
	s, clients := visibilityServer(t)
	s.cfg.data.Skills = &resource.Skills{}
	s.cfg.messages = map[int32]string{633: "guard %s %d", 657: "move"}
	s.cfg.setup.Numbers = map[string]int32{"battledebugmsg": 1}
	calls := 0
	s.itemRoll = func(lo, hi int) int { calls++; return lo }
	p, q := s.links[0], s.links[1]
	now := time.Unix(200, 0)
	h, ok := s.reserveBattle(p, 2, now)
	if !ok || s.joinBattle(h, p, 0) != 0 || s.joinBattle(h, q, 1) != 0 || !s.initializeBattle(h) {
		t.Fatal("battle")
	}
	b, _ := s.world.Battle(h)
	for i := range 2 {
		a := &b.Roster[i][0].Actor
		a.State = 3
		a.Player.State.HP = 100
		a.Player.Status.Values[0] = 100
		a.Player.Status.Values[4] = int32(100 - i*50)
		a.Commands[0].Action = 1
	}
	a := &b.Roster[0][0].Actor
	a.Player.State.DataFlags1 = 2
	a.Commands[0].Action = 2
	a.Commands[1] = resource.Command{Action: 1, Target: -1, Tech: -1}
	if err := s.executeBattleTurn(h, now.Add(time.Second)); err != nil {
		t.Fatal(err)
	}
	if err := s.executeBattleTurn(h, now); err == nil || calls != 1 || b.Now != 201 {
		t.Fatal("duplicate turn", err, calls)
	}
	if b.AtPosition(5) != &b.Roster[0][0] || b.Order[2].Position != 5 {
		t.Fatal("row change", b.Order)
	}
	for i, debug := range []string{textPacket("Zd", "move") + textPacket("Zd", "guard b 10") + textPacket("Zd", "guard a 5"), ""} {
		s.sendSelection(s.links[i], []byte("end\n"))
		want := Numbers("MTg", 10800, 0) + maskedNumbers("aPc", 16, 0) + debug + textPacket("LYIm", "M|POS|0|ACT|5|bg|a|bg|5|") + "end\n"
		buf := make([]byte, len(want))
		if _, err := io.ReadFull(clients[i], buf); err != nil || string(buf) != want {
			t.Fatal(i, err, string(buf), want)
		}
	}
	b.Round++
	if err := s.executeBattleTurn(h, now.Add(2*time.Second)); err != nil || string(b.Transcript) != "M|bg|5|bg|a|" || calls != 2 {
		t.Fatal(err, string(b.Transcript), calls)
	}
	if !s.releaseBattle(h) || s.executeBattleTurn(h, now) == nil {
		t.Fatal("released battle")
	}
}
