package app

import (
	"context"
	"errors"
	"net"
	"slices"
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/network"
	"github.com/dsc1025/cg-server/internal/session"
	"github.com/dsc1025/cg-server/internal/storage"
)

type stopStore struct {
	fakeWriter
	peers      []*network.Peer
	earlyClose bool
}

func (db *stopStore) Save(ctx context.Context, k storage.Lock, snap storage.Snapshot, l storage.Limits) error {
	for _, peer := range db.peers {
		select {
		case <-peer.Closed():
			db.earlyClose = true
		default:
		}
	}
	return db.fakeWriter.Save(ctx, k, snap, l)
}

func TestShutdownFullQueueAndRetry(t *testing.T) {
	p, f := newPersistenceTest(t, 1)
	s := server{table: p.table, saves: p, links: make(map[int]*link)}
	db := &stopStore{fakeWriter: f}
	p.db = db
	loop, err := game.NewLoop(time.Unix(0, 0), 0, nil)
	if err != nil {
		t.Fatal(err)
	}
	for i, name := range []string{"queued", "online", "second"} {
		id, v := attachPlayer(t, p, name)
		v.login.State.Gold = int32(i + 1)
		a, b := net.Pipe()
		peer := network.Open(a)
		t.Cleanup(func() { b.Close(); peer.Close(); peer.Wait() })
		db.peers = append(db.peers, peer)
		s.links[id.Slot] = &link{entry: p.table.Find(id), peer: peer, owner: v.lock.Key}
		s.slots = append(s.slots, id.Slot)
	}
	first := s.links[0].entry
	f.fail <- errors.New("database unavailable")
	f.fail <- errors.New("retry")
	if !first.Logout() || !p.save(first.ID) {
		t.Fatal("pending logout")
	}
	for range 2 {
		if err := s.shutdown(loop); err != nil {
			t.Fatal(err)
		}
	}
	if db.earlyClose || p.table.Count() != 0 || first.Phase() != session.Closed || len(p.pending)+len(p.queue.pending)+len(p.players)+len(s.links) != 0 || !s.dungeonWorkers.ClaimsDisabled {
		t.Fatal("incomplete shutdown", p.table.Count(), first.Phase())
	}
	for _, peer := range db.peers {
		select {
		case <-peer.Closed():
		default:
			t.Fatal("peer still open")
		}
	}
	var calls []int32
	for len(f.calls) > 0 {
		calls = append(calls, <-f.calls)
	}
	slices.Sort(calls)
	if !slices.Equal(calls, []int32{-3, -2, -1, -1, -1}) {
		t.Fatal(calls)
	}
}

func TestDrainOrphanedSave(t *testing.T) {
	p, f := newPersistenceTest(t, 1)
	_, v := attachPlayer(t, p, "orphan")
	v.guildWrite = &pendingJob{}
	_, other := attachPlayer(t, p, "independent")
	other.login.State.Gold = 91
	ctx, cancel := context.WithTimeout(t.Context(), time.Second)
	defer cancel()
	if err := p.drain(ctx); !errors.Is(err, storage.ErrConflict) || len(p.pending) != 1 || len(f.calls) != 1 || <-f.calls != -91 {
		t.Fatal(err, len(p.pending))
	}
	v.guildWrite = nil
	if err := p.drain(ctx); err != nil || len(f.calls) != 1 || p.table.Count() != 0 {
		t.Fatal(err)
	}
}

func TestDrainInstanceLost(t *testing.T) {
	p, f := newPersistenceTest(t, 1)
	attachPlayer(t, p, "owner")
	lost := make(chan error, 1)
	p.instanceLost = lost
	failure := errors.New("instance lost")
	lost <- failure
	if err := p.drain(t.Context()); !errors.Is(err, failure) || len(f.calls) != 0 || len(p.players) != 1 {
		t.Fatal(err)
	}
}

func TestRoundWatchOrder(t *testing.T) {
	pet, inventory, item := errors.New("pet"), errors.New("inventory"), errors.New("item")
	for _, want := range []error{pet, inventory, item, nil} {
		s := new(server)
		switch want {
		case pet:
			s.petWatchErr = pet
			fallthrough
		case inventory:
			s.inventoryErr = inventory
			fallthrough
		case item:
			s.itemWatchErr = item
		}
		var calls []game.Phase
		l, err := game.NewLoop(time.Unix(0, 0), 0, map[game.Phase]game.Step{
			game.Boxes:          func(game.Tick) error { calls = append(calls, game.Boxes); return nil },
			game.WatchResults:   func(tick game.Tick) error { calls = append(calls, game.WatchResults); return s.checkWatches(tick) },
			game.CollectBattles: func(game.Tick) error { calls = append(calls, game.CollectBattles); return nil },
		})
		if err != nil {
			t.Fatal(err)
		}
		order := []game.Phase{game.Boxes, game.WatchResults}
		if want == nil {
			order = append(order, game.CollectBattles)
		}
		if err := l.Step(time.Unix(2, 0)); !errors.Is(err, want) || !slices.Equal(calls, order) {
			t.Fatal(want, err, calls)
		}
	}
}

func TestInventoryNoticeFailure(t *testing.T) {
	s, v, _ := cardFixture(t, "")
	p := s.links[0]
	v.login.Items[8].Fields[68] = 1
	v.login.Items[8].Fields[69] = 9
	p.peer.Close()
	s.expireInventory(p, v, 10)
	if v.login.Items[8] != nil || !p.entry.Closing || s.inventoryErr == nil || s.checkWatches(game.Tick{}) != s.inventoryErr {
		t.Fatal("expiry notification failure")
	}
}

func TestStopAtPhaseBoundary(t *testing.T) {
	for _, mode := range []string{"signal", "failure"} {
		t.Run(mode, func(t *testing.T) {
			p, f := newPersistenceTest(t, 1)
			s := server{saves: p, table: p.table}
			id, v := attachPlayer(t, p, "saved")
			v.login.State.Gold = 11
			if !p.checkpoint(id) {
				t.Fatal("checkpoint")
			}
			v.login.State.Gold = 22
			ctx, cancel := context.WithCancel(t.Context())
			defer cancel()
			failed := errors.New("watch")
			var phases []game.Phase
			steps := map[game.Phase]game.Step{}
			for _, phase := range []game.Phase{game.Connections, game.Battles, game.SpawnNPC, game.Dungeons, game.Boxes, game.WatchResults, game.CollectBattles} {
				steps[phase] = func(tick game.Tick) error {
					if tick.Draining {
						return s.step(tick)
					}
					phases = append(phases, phase)
					if phase == game.Connections && mode == "signal" {
						cancel()
					}
					if phase == game.WatchResults {
						s.petWatchErr = failed
						return s.checkWatches(tick)
					}
					return nil
				}
			}
			l, err := game.NewLoop(time.Unix(0, 0), 0, steps)
			if err != nil {
				t.Fatal(err)
			}
			err = l.StepContext(ctx, time.Unix(2, 0))
			if mode == "signal" && (!errors.Is(err, context.Canceled) || len(phases) != 1) || mode == "failure" && (!errors.Is(err, failed) || len(phases) != 6) {
				t.Fatal(err, phases)
			}
			if err := s.shutdown(l); err != nil {
				t.Fatal(err)
			}
			if len(f.calls) != 2 || <-f.calls != 11 || <-f.calls != -22 || p.table.Count() != 0 {
				t.Fatal("lost save")
			}
			if _, ok := s.reserveBattle(nil, 2, time.Unix(3, 0)); ok {
				t.Fatal("battle during drain")
			}
			before := len(phases)
			if err := l.Step(time.Unix(4, 0)); err != nil || len(phases) != before {
				t.Fatal(err, phases)
			}
		})
	}
}
