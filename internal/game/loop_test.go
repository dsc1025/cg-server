package game

import (
	"errors"
	"slices"
	"testing"
	"time"
)

func TestSpawnClock(t *testing.T) {
	start := time.Unix(0, 0)
	var calls []Phase
	steps := map[Phase]Step{}
	for _, p := range []Phase{Connections, SpawnNPC, Dungeons, Boxes} {
		steps[p] = func(Tick) error { calls = append(calls, p); return nil }
	}
	l, err := NewLoop(start, 0, steps)
	if err != nil {
		t.Fatal(err)
	}
	for _, tc := range []struct {
		us    int64
		spawn bool
	}{
		{999999, false}, {1000000, true}, {13000000, true}, {13000001, false},
		{13000000 + 1<<32 + 999999, false}, {13000000 + 1<<32 + 1000000, true},
	} {
		calls = nil
		if err := l.Step(start.Add(time.Duration(tc.us) * time.Microsecond)); err != nil {
			t.Fatal(err)
		}
		want := []Phase{Connections, Dungeons, Boxes}
		if tc.spawn {
			want = []Phase{Connections, SpawnNPC, Dungeons, Boxes}
		}
		if !slices.Equal(calls, want) {
			t.Fatal(tc, calls)
		}
	}
	l.SetOffset(time.Second)
	calls = nil
	if err := l.Step(start.Add(14 * time.Second)); err != nil || len(calls) != 4 {
		t.Fatal(err, calls)
	}
}

func TestLoopOrder(t *testing.T) {
	start := time.Unix(100, 0)
	var got []Phase
	steps := make(map[Phase]Step)
	for p := range phaseCount {
		steps[p] = func(tick Tick) error {
			if tick.Game.Sub(tick.Wall) != time.Hour {
				t.Fatal("wrong game clock")
			}
			got = append(got, p)
			return nil
		}
	}
	l, err := NewLoop(start, time.Hour, steps)
	if err != nil {
		t.Fatal(err)
	}
	all := []Phase{Ships, Accept, Houses, NPCEvents, Upstream, GuildReviews, Results, Walk,
		PetMail, Connections, Battles, SpawnNPC, Dungeons, Boxes, WatchResults, CollectBattles}
	for _, elapsed := range []time.Duration{time.Second, 5 * time.Second} {
		got = nil
		if err := l.Step(start.Add(elapsed)); err != nil || !slices.Equal(got, all) {
			t.Fatalf("step: %v %v", got, err)
		}
	}
	got = nil
	l.Drain()
	l.Drain()
	if err := l.Step(start.Add(7 * time.Second)); err != nil || !slices.Equal(got, []Phase{Results, Connections}) {
		t.Fatalf("drain: %v %v", got, err)
	}
}

func TestBacklogAndDrainDuringRound(t *testing.T) {
	start := time.Unix(100, 0)
	q, err := NewQueue[int](CompletionBudget+1, CompletionBudget)
	if err != nil {
		t.Fatal(err)
	}
	for i := range CompletionBudget + 1 {
		if !q.TryPush(i) {
			t.Fatal("unexpected rejection")
		}
	}
	var loop *Loop
	var completed, spawned, flushed int
	loop, err = NewLoop(start, 0, map[Phase]Step{
		Results: func(tick Tick) error {
			q.Consume(func(n int) {
				if n != completed {
					t.Fatal("out-of-order completion")
				}
				completed++
			})
			if completed == CompletionBudget {
				if loop.Step(tick.Wall) == nil {
					t.Fatal("accepted reentrant tick")
				}
				loop.Drain()
			}
			return nil
		},
		Connections: func(tick Tick) error {
			if !tick.Draining {
				t.Fatal("connection missed drain")
			}
			flushed++
			return nil
		},
		SpawnNPC: func(Tick) error {
			spawned++
			return nil
		},
	})
	if err != nil {
		t.Fatal(err)
	}
	for i := range 2 {
		if err := loop.Step(start.Add(time.Second)); err != nil {
			t.Fatal(err)
		}
		if completed != CompletionBudget+i || spawned != 0 || flushed != i+1 {
			t.Fatalf("round %d: completed=%d spawned=%d flushed=%d", i, completed, spawned, flushed)
		}
	}
}

func TestStepError(t *testing.T) {
	want := errors.New("broken timer")
	l, err := NewLoop(time.Time{}, 0, map[Phase]Step{
		Walk:    func(Tick) error { return want },
		Battles: func(Tick) error { t.Fatal("advanced after error"); return nil },
	})
	if err != nil || !errors.Is(l.Step(time.Time{}), want) {
		t.Fatal("lost phase error")
	}
}
