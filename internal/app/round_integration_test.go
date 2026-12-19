package app

import (
	"context"
	"net"
	"slices"
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/network"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/session"
	"github.com/dsc1025/cg-server/internal/storage"
)

type roundStore struct {
	fakeWriter
	selectProbe
	saved storage.Snapshot
}

func (r *roundStore) Save(ctx context.Context, k storage.Lock, snap storage.Snapshot, l storage.Limits) error {
	if err := r.fakeWriter.Save(ctx, k, snap, l); err != nil {
		return err
	}
	r.saved = snap
	return nil
}
func (r *roundStore) SelectCharacter(_ context.Context, k storage.Lock, _ string, _ int32, _ int) (storage.Selected, error) {
	return storage.Selected{Lock: k, Bundle: r.saved.Copy()}, nil
}

func worldSteps(t *testing.T, s *server) map[game.Phase]game.Step {
	t.Helper()
	s.socket = new(network.Listener)
	s.saves.table = s.table
	s.saves.queue = testOrdered(t, 4)
	steps := map[game.Phase]game.Step{game.Accept: s.accept, game.Connections: s.step}
	s.bindWorldSteps(steps, t.Context(), game.NPCFactory{})
	return steps
}

func TestWorldRoundIntegration(t *testing.T) {
	s := walkServer(t)
	gameplayRouter(s)
	steps := worldSteps(t, s)
	f := fakeWriter{calls: make(chan int32, 16)}
	probe := &roundStore{fakeWriter: f}
	s.saves.db = probe
	s.saves.leaving = s.removePlayer
	old := s.links[10].entry.ID
	disconnected := s.saves.players[old]
	disconnected.login.State.Gold = 37
	disconnected.bundle.Main[265] = storage.Cell{Text: string(disconnected.lock.Key.Account), Valid: true}
	disconnected.bundle.Main[49] = storage.Cell{Text: "1", Valid: true}
	db := &guildProbe{reviewStatus: storage.ReviewConflict}
	s.guildDB = db
	s.loadGuildReviews([]storage.Review{{Operation: 1, GlobalID: 2, Status: storage.ReviewPending}})
	s.cfg.data.Dungeons = resource.NewActiveDungeons(1)
	s.cfg.setup.Numbers = map[string]int32{"itemboxentrynum": 2, "golddeletetime": 2}
	s.cfg.data.NPCs = []resource.NPC{{Type: 8, Fields: [22]int32{6: 1, 7: 20, 8: 20, 9: 20, 10: 20, 20: 1}}}
	s.ships = map[int32]*game.Ship{1: game.NewShip(resource.Ship{Fields: [34]int32{0: 1, 18: 1, 19: 2, 20: 10, 21: 30, 22: 1, 23: 20, 24: 60}})}
	h := pollDuel(t, s, 3)
	b, _ := s.world.Battle(h)
	b.AbortPending = true
	p := s.links[0]
	v := s.observer(p)
	v.walk.commands = "cc"
	v.walk.last = time.Unix(199, 750000000).UnixMicro()
	gold, ok := s.world.DropGold(cell(p), 1, 197)
	if !ok {
		t.Fatal("gold")
	}
	if err := s.links[9].stream.Append([]byte("unknown \nzA \n")); err != nil {
		t.Fatal(err)
	}
	var trace []game.Phase
	for phase, run := range steps {
		steps[phase] = func(tick game.Tick) error {
			trace = append(trace, phase)
			if phase == game.Connections && !tick.Draining && s.houseChecked != uint32(tick.Game.Unix()) {
				t.Fatal("house clock")
			}
			return run(tick)
		}
	}
	now := time.Unix(100, 0)
	l, err := game.NewLoop(now.Add(-time.Second), 100*time.Second, steps)
	if err != nil {
		t.Fatal(err)
	}
	full := []game.Phase{game.Ships, game.Accept, game.Houses, game.NPCEvents, game.GuildReviews, game.Results, game.Walk, game.PetMail, game.Connections, game.Battles, game.SpawnNPC, game.Dungeons, game.Boxes, game.WatchResults}
	step := func(want []game.Phase) {
		t.Helper()
		trace = nil
		if err := l.Step(now); err != nil || !slices.Equal(trace, want) {
			t.Fatal(err, trace)
		}
	}
	step(full)
	if s.ships[1].Docked() || v.login.State.X != 41 || v.walk.commands != "c" || s.world.GroundActive(gold) || s.links[10] != nil || s.links[9].stream.Buffered() == 0 || s.world.Usage().NPCs.Used != 1 || s.dungeonClock != 201 || s.boxes.next != 260 {
		t.Fatal("first round", s.ships[1], v.login.State.X, v.walk.commands, s.world.Usage(), s.dungeonClock, s.boxes.next)
	}
	if _, live := s.world.Battle(h); live {
		t.Fatal("battle survived")
	}
	short := slices.Delete(slices.Clone(full), 10, 11)
	step(short)
	if s.links[9] == nil || s.links[9].stream.Buffered() != 0 || v.login.State.X != 41 {
		t.Fatal("packet budget")
	}
	deadline := time.Now().Add(3 * time.Second)
	wait := func() {
		t.Helper()
		for len(s.saves.queue.pending) > 0 {
			if time.Now().After(deadline) {
				t.Fatal("results timeout")
			}
			time.Sleep(time.Millisecond)
			step(short)
		}
	}
	wait()
	if s.table.Find(old) != nil || db.checks != 1 || db.finishes != 1 || len(f.calls) != 1 || <-f.calls != -37 {
		t.Fatal("ownership", s.table.Find(old), db.checks, db.finishes, len(f.calls))
	}
	a, client := net.Pipe()
	s.attach(a, false, now)
	q := s.links[10]
	if q == nil {
		t.Fatal("slot not available")
	}
	defer func() { client.Close(); q.peer.Close(); q.peer.Wait() }()
	if q.entry.ID == old || !q.entry.BeginAuth(disconnected.lock.Key.Account) || !s.table.Authenticated(q.entry.ID, true) {
		t.Fatal("reconnect")
	}
	disconnected.login.State.Gold = 0
	s.route.handlers["select"] = s.selectCharacter(probe, func(link *link, sel storage.Selected, _ [2]int32) bool {
		if link != q || !s.table.Loaded(q.entry.ID, sel.Lock.Key, true) {
			return false
		}
		q.owner = sel.Lock.Key
		fresh := &player{world: s.world, bundle: sel.Bundle, lock: sel.Lock}
		state, err := sel.Bundle.Main.Decode()
		if err != nil {
			t.Fatal(err)
		}
		fresh.login.State = state
		fresh.presence, ok = s.world.Enter(q.entry.ID, q.owner, &fresh.login)
		if !ok {
			t.Fatal("enter")
		}
		s.saves.players[q.entry.ID] = fresh
		q.recipient.Scene.Floor = state.Floor
		q.recipient.X, q.recipient.Y = state.X, state.Y
		return true
	})
	if err := q.stream.Append([]byte("emRV 1 a b \n")); err != nil {
		t.Fatal(err)
	}
	step(short)
	if q.entry.Phase() != session.Loading {
		t.Fatal(q.entry.Phase())
	}
	wait()
	if fresh := s.observer(q); fresh == nil || fresh == disconnected || fresh.login.State.Gold != 37 || probe.unlocked != (storage.Lock{}) {
		t.Fatal("reconnect owner")
	}
	l.Drain()
	now = now.Add(5 * time.Second)
	step([]game.Phase{game.Results, game.Connections})
	if v.login.State.X != 41 || s.houseChecked != 200 || s.dungeonClock != 201 {
		t.Fatal("drain advanced gameplay")
	}
}
