package app

import (
	"context"
	"errors"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/session"
	"github.com/dsc1025/cg-server/internal/storage"
	"testing"
	"time"
)

type fakeWriter struct {
	calls chan int32
	fail  chan error
}

func (f fakeWriter) record(s storage.Snapshot, logout bool) error {
	b := s.Copy()
	v, e := b.Main.Decode()
	if e != nil {
		return e
	}
	n := v.Gold
	if logout {
		n = -n
	}
	f.calls <- n
	select {
	case err := <-f.fail:
		return err
	default:
		return nil
	}
}
func (f fakeWriter) Checkpoint(_ context.Context, _ storage.Lock, s storage.Snapshot, _ storage.Limits) error {
	return f.record(s, false)
}
func (f fakeWriter) Save(_ context.Context, _ storage.Lock, s storage.Snapshot, _ storage.Limits) error {
	return f.record(s, true)
}
func attachPlayer(t *testing.T, p *persistence, name string) (session.ID, *player) {
	e := p.table.Attach("ip", 0, false)
	if e == nil {
		t.Fatal("attach")
	}
	v := &player{}
	v.bundle.Main[265] = storage.Cell{Text: name, Valid: true}
	v.bundle.Main[49] = storage.Cell{Text: "1", Valid: true}
	v.login.State, _ = v.bundle.Main.Decode()
	v.login.State.WhichType = 1
	if !e.BeginAuth(character.AccountID(name)) || !p.table.Authenticated(e.ID, true) || !e.Select(1) || !p.table.Loaded(e.ID, e.Owner(), true) {
		t.Fatal("online")
	}
	v.lock.Key = e.Owner()
	p.players[e.ID] = v
	return e.ID, v
}
func newPersistenceTest(t *testing.T, limit int) (*persistence, fakeWriter) {
	f := fakeWriter{make(chan int32, 20), make(chan error, 2)}
	return &persistence{db: f, table: session.NewTable(12, "", 1), queue: testOrdered(t, limit), players: make(map[session.ID]*player)}, f
}
func TestCheckpoint(t *testing.T) {
	p, f := newPersistenceTest(t, 3)
	id, v := attachPlayer(t, p, "a")
	for i := int32(1); i <= 2; i++ {
		v.login.State.Gold = i
		if !p.checkpoint(id) || !p.checkpoint(id) {
			t.Fatal("queue")
		}
		v.login.State.Gold = 99
		drainUntil(t, p.queue, func() bool { return v.checkpoint == nil })
		if len(f.calls) != 1 || <-f.calls != i || !p.table.Find(id).Owns(v.lock.Key) {
			t.Fatal(i)
		}
	}
	v.login.State.Gold = 3
	s, e := v.bundle.Freeze(v.lock.Key, v.login.State)
	if e != nil {
		t.Fatal(e)
	}
	p.queue.submit(orderedJob{kind: jobSAVE, key: v.lock.Key, work: func(ctx context.Context) error { return f.Save(ctx, v.lock, s, v.limits) }})
	drainUntil(t, p.queue, func() bool { return len(p.queue.pending) == 0 })
	if <-f.calls != -3 {
		t.Fatal("save")
	}
}

func TestDisconnectRetry(t *testing.T) {
	p, f := newPersistenceTest(t, 1)
	id, v := attachPlayer(t, p, "a")
	v.login.State.Gold = 44
	if !p.checkpoint(id) || !p.table.Disconnect(id, true) || p.save(id) || p.players[id] != v || len(p.pending) != 1 {
		t.Fatal("queue full")
	}
	v.login.State.Gold = 55
	drainUntil(t, p.queue, func() bool { return v.checkpoint == nil })
	if <-f.calls != 44 {
		t.Fatal("checkpoint")
	}
	f.fail <- errors.New("transient")
	if !p.save(id) || p.save(id) || p.players[id] != nil || !p.table.Locked("a") {
		t.Fatal("transfer")
	}
	drainUntil(t, p.queue, func() bool { return p.queue.pending[0].phase == retryable })
	if !p.table.Locked("a") || <-f.calls != -44 {
		t.Fatal("lost lock")
	}
	p.results(game.Tick{Wall: time.Now()})
	drainUntil(t, p.queue, func() bool { return p.table.Find(id) == nil })
	next, _ := attachPlayer(t, p, "a")
	if next.Slot != id.Slot || next.Serial == id.Serial || <-f.calls != -44 || p.table.Saved(id, v.lock.Key, true) || !p.table.Find(next).Owns(v.lock.Key) {
		t.Fatal("relogin")
	}
}

func TestIndependentSaves(t *testing.T) {
	p, f := newPersistenceTest(t, 4)
	a, x := attachPlayer(t, p, "a")
	b, y := attachPlayer(t, p, "b")
	x.login.State.Gold = 60
	y.login.State.Gold = 140
	if !p.table.Disconnect(a, false) || !p.save(a) {
		t.Fatal("first logout")
	}
	drainUntil(t, p.queue, func() bool { return p.table.Find(a) == nil })
	if <-f.calls != -60 || p.table.Locked("a") || !p.table.Locked("b") {
		t.Fatal("partial commit")
	}
	f.fail <- errors.New("second rollback")
	if !p.table.Disconnect(b, false) || !p.save(b) {
		t.Fatal("second logout")
	}
	drainUntil(t, p.queue, func() bool { return p.queue.pending[0].phase == retryable })
	if <-f.calls != -140 || !p.table.Locked("b") || p.table.Locked("a") {
		t.Fatal("lost independent locks")
	}
	if !p.queue.retry(p.queue.pending[0]) {
		t.Fatal("retry")
	}
	drainUntil(t, p.queue, func() bool { return p.table.Count() == 0 })
	if <-f.calls != -140 || len(f.calls) != 0 {
		t.Fatal("wrong replay")
	}
}

func TestDrainPending(t *testing.T) {
	p, f := newPersistenceTest(t, 1)
	id, v := attachPlayer(t, p, "a")
	v.login.State.Gold = 11
	if !p.checkpoint(id) {
		t.Fatal("checkpoint")
	}
	v.login.State.Gold = 22
	ctx, cancel := context.WithTimeout(t.Context(), time.Second)
	defer cancel()
	if err := p.drain(ctx); err != nil || p.table.Count() != 0 || len(f.calls) != 2 || <-f.calls != 11 || <-f.calls != -22 {
		t.Fatal(err)
	}
}

func TestSnapshotBeforeLeave(t *testing.T) {
	p, f := newPersistenceTest(t, 2)
	d := &resource.Data{Maps: resource.Maps{{Floor: 1}: {Width: 5, Height: 5}}}
	w, err := game.NewWorld(d, game.Capacity{Connections: 1, Items: 2, Pets: 1, Objects: 1, Battles: 1})
	if err != nil {
		t.Fatal(err)
	}
	for range 4 {
		id, v := attachPlayer(t, p, "a")
		v.login.State.Floor = 1
		v.login.State.Gold = 43
		v.world = w
		presence, ok := w.Enter(id, v.lock.Key, &v.login)
		if !ok {
			t.Fatal("admission")
		}
		v.presence = presence
		v.walk.commands = "cc"
		p.leaving = func(key session.ID, owner *player) {
			if key != id || owner != v || len(p.pending) != 1 {
				t.Fatal("missing snapshot")
			}
			owner.login.State.Gold = 0
		}
		if !p.table.Disconnect(id, true) || !p.save(id) || v.presence != nil || v.walk.commands != "" {
			t.Fatal("detach")
		}
		if _, ok := w.Player(presence.Actor); ok {
			t.Fatal("actor")
		}
		drainUntil(t, p.queue, func() bool { return p.table.Find(id) == nil })
		if <-f.calls != -43 {
			t.Fatal("snapshot")
		}
	}
}
