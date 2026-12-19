package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"io"
	"testing"
	"time"
)

func TestBattleOutputLifetime(t *testing.T) {
	s, clients := visibilityServerWithBattles(t, 2)
	h := pollDuel(t, s, 0)
	live := pollDuel(t, s, 3)
	old, _ := s.world.Battle(h)
	active, _ := s.world.Battle(live)
	for _, b := range []*game.BattleRuntime{old, active} {
		b.BeginCommands(200)
		b.Output.Append("normal")
		b.Deferred.Append("deferred")
		b.Transcript.Append("report")
	}
	old.AbortPending = true
	tick := game.Tick{Game: time.Unix(200, 0), Draining: true}
	if err := s.tickBattles(tick); err != nil || string(old.Output) != "normal" {
		t.Fatal("drain", err)
	}
	s.sendSelection(s.links[9], old.Output)
	tick.Draining = false
	if err := s.tickBattles(tick); err != nil {
		t.Fatal(err)
	}
	if _, ok := s.world.Battle(h); ok || old.Output != nil || old.Deferred != nil || old.Transcript != nil {
		t.Fatal("released output")
	}
	if string(active.Output) != "normal" || string(active.Deferred) != "deferred" || string(active.Transcript) != "report" {
		t.Fatal("active output")
	}
	next, ok := s.world.AcquireBattle(201, s.itemRoll)
	if !ok || next == h || next.Number() != h.Number() {
		t.Fatal("reuse")
	}
	fresh, _ := s.world.Battle(next)
	if fresh.Output != nil || fresh.Deferred != nil || fresh.Transcript != nil {
		t.Fatal("stale output")
	}
	fresh.Output.Append("new")
	buf := make([]byte, len("normal"))
	if _, err := io.ReadFull(clients[9], buf); err != nil || string(buf) != "normal" {
		t.Fatal(string(buf), err)
	}
}

func TestBattleWatchSlots(t *testing.T) {
	s, _ := visibilityServerWithBattles(t, 3)
	s.itemRoll = func(lo, hi int) int { return lo }
	now := time.Unix(42, 0)
	h, ok := s.reserveBattle(s.links[0], 2, now)
	if !ok || s.joinBattle(h, s.links[0], 0) != 0 {
		t.Fatal("duel")
	}
	root, _ := s.world.Battle(h)
	root.Round, root.Resource = 8, 300
	first, ok := s.watchBattle(s.links[1], h, now)
	if !ok {
		t.Fatal("watch")
	}
	for i := 2; i <= 5; i++ {
		if s.joinBattle(first, s.links[i], 0) != 0 {
			t.Fatal(i)
		}
	}
	if s.joinBattle(first, s.links[6], 0) != 4 || s.joinBattle(first, s.links[3], 0) != 9 || s.joinBattle(first, s.links[6], 1) != 5 {
		t.Fatal("slot guard")
	}
	second, ok := s.watchBattle(s.links[6], h, now)
	if !ok {
		t.Fatal("second watch")
	}
	node, _ := s.world.Battle(second)
	if node.Phase != 6 || node.Round != 8 || node.Resource != 300 || root.Watcher != second || node.Watcher != first {
		t.Fatal("chain")
	}
	if !s.releaseBattle(second) || root.Watcher != first || s.observer(s.links[6]).walk.battle {
		t.Fatal("unlink")
	}
	if !s.releaseBattle(first) || root.Watcher != (battleHandle{}) || !s.observer(s.links[0]).walk.battle {
		t.Fatal("root")
	}
	for i := 1; i <= 6; i++ {
		if s.links[i].recipient.Battle != -1 || s.observer(s.links[i]).walk.battle {
			t.Fatal(i)
		}
	}
	if !s.releaseBattle(h) {
		t.Fatal("release")
	}
	if _, ok := s.watchBattle(s.links[1], h, now); ok {
		t.Fatal("stale target")
	}
}

func TestBattleBindings(t *testing.T) {
	s, clients := visibilityServer(t)
	s.cfg.messages = map[int32]string{699: "locked", 657: "swap"}
	s.cfg.setup.Numbers = map[string]int32{"battledebugmsg": 1}
	draws := 0
	s.itemRoll = func(lo, hi int) int { draws++; return lo }
	p, q := s.links[0], s.links[1]
	v, u := s.observer(p), s.observer(q)
	v.login.Status.LevelLimit = 50
	v.login.State.DataFlags1 = 2
	v.login.State.Level, u.login.State.Level = 10, 10
	now := time.Unix(100, 123456789)
	h, ok := s.reserveBattle(p, 1, now)
	if !ok || s.joinBattle(h, p, 0) != 0 || s.joinBattle(h, q, 0) != 0 || s.joinBattle(h, p, 0) != 9 {
		t.Fatal("join")
	}
	b, _ := s.world.Battle(h)
	if b.Created != 100 || b.Microseconds != 123456 || b.Initiator != v.presence.Actor.Number() || !v.walk.battle || q.recipient.Battle != int32(b.Number) {
		t.Fatal("context")
	}
	if _, ok := s.reserveBattle(s.links[2], 1, now); ok {
		t.Fatal("full")
	}
	if _, code := b.Insert(1, 0, game.BattleActor{Number: 20, Enemy: game.BattleView{Kind: 2, Level: 10}}); code != 0 {
		t.Fatal(code)
	}
	if !s.initializeBattle(h) || draws != 1 || !b.Surprised {
		t.Fatal("initialize")
	}
	for i, want := range []string{textPacket("Zd", "locked") + textPacket("Zd", "swap"), ""} {
		s.sendSelection(s.links[i], []byte("end\n"))
		want += "end\n"
		buf := make([]byte, len(want))
		if _, err := io.ReadFull(clients[i], buf); err != nil || string(buf) != want {
			t.Fatal(i, string(buf), err)
		}
	}
	q.entry.Closing = true
	if !s.releaseBattle(h) || s.releaseBattle(h) || v.walk.battle || u.walk.battle || p.recipient.Battle != -1 || q.recipient.Battle != -1 {
		t.Fatal("cleanup")
	}
	h2, ok := s.reserveBattle(p, 2, now)
	if !ok || s.joinBattle(h2, p, 1) != 0 || s.releaseBattle(h) || !v.walk.battle || s.initializeBattle(h) {
		t.Fatal("stale callback")
	}
	if !s.initializeBattle(h2) || draws != 1 || !s.releaseBattle(h2) {
		t.Fatal("duel")
	}
}
