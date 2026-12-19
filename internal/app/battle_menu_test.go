package app

import (
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
	"testing"
	"time"
)

func battleMenuFixture(t *testing.T) (*server, func(string) string) {
	t.Helper()
	s, _ := visibilityServerWithBattles(t, 3)
	s.cfg.primary = config.Primary{}
	s.cfg.messages = map[int32]string{1329: "empty", 1331: "closed", 1337: "gone", 1335: "solo", 682: "watch"}
	s.itemRoll = func(lo, hi int) int { return lo }
	p := s.links[0]
	s.observer(p).login.State.Dir = 2
	r := router{handlers: map[string]handler{"watch_start": s.receiveBattleMenu, "watch_window": s.receiveBattleMenu}}
	return s, func(line string) string {
		t.Helper()
		status, out := r.route(p.entry, p.owner, []byte(line), time.Unix(200, 0))
		if status != handled {
			t.Fatal(status, line)
		}
		return string(out)
	}
}
func placeBattlePlayer(t *testing.T, s *server, slot int, c game.Cell) *player {
	t.Helper()
	p := s.links[slot]
	v := s.observer(p)
	p.recipient.Scene.Floor, p.recipient.X, p.recipient.Y = c.Floor, c.X, c.Y
	v.login.State.Floor, v.login.State.X, v.login.State.Y = c.Floor, c.X, c.Y
	if !s.world.Objects.Move(v.presence.Object, c) || s.observer(p) == nil {
		t.Fatal("move", slot)
	}
	return v
}

func TestBattleDuelMenu(t *testing.T) {
	s, send := battleMenuFixture(t)
	start := Numbers("ik", 40, 30)
	reset := Numbers("dAgg", 0, 0)
	if got := send(start); got != reset+textPacket("Zd", "empty") {
		t.Fatal(got)
	}
	c := game.Cell{Floor: 1, X: 41, Y: 30}
	u := placeBattlePlayer(t, s, 1, c)
	if got := send(start); got != reset+textPacket("Zd", "closed") {
		t.Fatal(got)
	}
	u.login.State.DataFlags1 |= 16
	m := placeBattlePlayer(t, s, 2, c)
	m.login.State.DataFlags1 |= 16
	v := s.observer(s.links[0])
	if got := send(start); !strings.HasPrefix(got, "BZ ") || len(v.battleChoices) != 2 {
		t.Fatal(got)
	}
	if got := send(Numbers("xD", 40, 30, 2, -1, 2)); got != reset || v.walk.battle {
		t.Fatal(got)
	}
	send(start)
	target := s.saves.players[v.battleChoices[0].ref.id]
	target.login.State.DataFlags1 &^= 16
	reply := Numbers("xD", 40, 30, 2, -1, 0, 1)
	if got := send(reply); got != textPacket("Zd", "gone")+reset {
		t.Fatal(got)
	}
	if send(reply) != "" || v.walk.battle {
		t.Fatal("replay")
	}
	if got := send(start); got != "" || !v.walk.battle {
		t.Fatal(got)
	}
	h := v.battle
	if b, ok := s.world.Battle(h); !ok || b.Type != 2 || b.Resource != ^uint32(0) || send(start) != "" || v.battle != h {
		t.Fatal("duel")
	}
}
func TestBattleWatchFloorAndDisconnect(t *testing.T) {
	s, send := battleMenuFixture(t)
	root := pollDuel(t, s, 1)
	placeBattlePlayer(t, s, 1, game.Cell{Floor: 1, X: 41, Y: 30})
	s.cfg.primary["battlewatchfloormode"] = "1"
	start := Numbers("IMv", 40, 30)
	p := s.links[0]
	v := s.observer(p)
	if send(start) != "" || v.walk.battle {
		t.Fatal("restricted")
	}
	s.cfg.primary["battlewatchfloor"] = "10,1"
	if got := send(start); got != textPacket("LYIm", "P|14|40|0|0") {
		t.Fatal(got)
	}
	watch := v.battle
	b, _ := s.world.Battle(root)
	if watch == (battleHandle{}) || b.Watcher != watch || send(start) != "" || v.battle != watch {
		t.Fatal("duplicate")
	}
	p.entry.Closing = true
	s.removePlayer(p.entry.ID, v)
	if _, ok := s.world.Battle(watch); ok || b.Watcher != (battleHandle{}) || v.walk.battle {
		t.Fatal("watch disconnect")
	}
}
func TestBattleWatchStaleChoice(t *testing.T) {
	s, send := battleMenuFixture(t)
	root := pollDuel(t, s, 1)
	for i := 1; i <= 2; i++ {
		placeBattlePlayer(t, s, i, game.Cell{Floor: 1, X: 41, Y: 30})
	}
	if got := send(Numbers("IMv", 40, 30)); !strings.HasPrefix(got, "BZ ") {
		t.Fatal(got)
	}
	for i := 0; i < 3; i++ {
		if !s.releaseBattle(root) {
			t.Fatal("release")
		}
		root = pollDuel(t, s, 1)
	}
	v := s.observer(s.links[0])
	old := v.battleChoices[0].battle
	if old.Number() != root.Number() || old == root {
		t.Fatal("fixture did not reuse slot")
	}
	if got := send(Numbers("xD", 40, 30, 5, -1, 0, 1)); got != Numbers("dAgg", 0, 0) || v.walk.battle {
		t.Fatal(got)
	}
}
func TestBattleReleaseWithWatchers(t *testing.T) {
	s, _ := battleMenuFixture(t)
	root := pollDuel(t, s, 1)
	now := time.Unix(202, 0)
	first, ok := s.watchBattle(s.links[0], root, now)
	if !ok {
		t.Fatal("first")
	}
	second, ok := s.watchBattle(s.links[3], root, now)
	if !ok || !s.releaseBattle(root) {
		t.Fatal("release")
	}
	for _, h := range []battleHandle{root, first, second} {
		if _, live := s.world.Battle(h); live {
			t.Fatal("leaked battle", h.Number())
		}
	}
	for i := 0; i < 4; i++ {
		p := s.links[i]
		if v := s.observer(p); v.walk.battle || v.battle != (battleHandle{}) || p.recipient.Battle != -1 {
			t.Fatal("bound", i)
		}
	}
}

func TestBattleRingMenu(t *testing.T) {
	s, send := battleMenuFixture(t)
	s.cfg.data.Maps[resource.Location{Floor: 1401}] = &resource.Map{Width: 100, Height: 100}
	h := pollDuel(t, s, 1)
	for i := 1; i <= 2; i++ {
		placeBattlePlayer(t, s, i, game.Cell{Floor: 1401, X: 33 + int32(i), Y: 31})
	}
	p := s.links[0]
	v := s.observer(p)
	c := gmCall{s: s, p: p, v: v, name: "ringwatch"}
	if got := c.watch(); !strings.Contains(got, "BZ ") || len(v.battleChoices) != 1 || !strings.Contains(v.battleChoices[0].label, " VS ") {
		t.Fatal(got)
	}
	if got := send(Numbers("xD", 40, 30, 369, -1, 0, 1)); got != textPacket("LYIm", "P|14|40|0|0") {
		t.Fatal(got)
	}
	if b, ok := s.world.Battle(v.battle); !ok || b.Observed != h {
		t.Fatal("ring")
	}
}
