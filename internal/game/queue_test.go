package game

import (
	"context"
	"errors"
	"testing"
	"time"
)

func TestQueueBackpressure(t *testing.T) {
	q, err := NewQueue[int](2, 1)
	if err != nil || !q.TryPush(1) || !q.TryPush(2) || q.TryPush(3) {
		t.Fatal("wrong backpressure")
	}
	for want := 1; want <= 2; want++ {
		if q.Consume(func(n int) {
			if n != want {
				t.Fatal("wrong order")
			}
		}) != 1 {
			t.Fatal("wrong budget")
		}
	}
}

func TestSlowConnection(t *testing.T) {
	slow, err := NewMailbox(1, 1, 1)
	if err != nil || !slow.Output.TryPush([]byte{1}) {
		t.Fatal("failed to fill output")
	}
	fast, err := NewMailbox(2, 1, 1)
	if err != nil || !fast.Input.TryPush([]byte{2}) || !fast.Input.TryPush([]byte{3}) {
		t.Fatal("failed to queue packets")
	}
	for _, want := range []byte{2, 3} {
		if slow.Output.TryPush([]byte{4}) {
			t.Fatal("overwrote pending packet")
		}
		if fast.Input.Consume(func(packet []byte) {
			if packet[0] != want {
				t.Fatal("wrong packet")
			}
		}) != 1 {
			t.Fatal("wrong connection budget")
		}
	}
}

func TestWorkerDrain(t *testing.T) {
	ctx, cancel := context.WithCancel(t.Context())
	defer cancel()
	gate := make(chan struct{})
	w, err := NewWorkers(ctx, 1, 1, 1, CompletionBudget, func(ctx context.Context, n int) (int, error) {
		select {
		case <-gate:
			return n, nil
		case <-ctx.Done():
			return 0, ctx.Err()
		}
	})
	if err != nil || !w.TrySubmit(1) || w.TrySubmit(2) {
		t.Fatal("rejected job must stay with producer")
	}
	var ticks int
	l, err := NewLoop(time.Time{}, 0, map[Phase]Step{
		Results: func(Tick) error {
			w.Collect(func(Result[int, int]) { t.Fatal("premature result") })
			return nil
		},
		Walk: func(Tick) error {
			ticks++
			return nil
		},
	})
	if err != nil || l.Step(time.Time{}) != nil || ticks != 1 {
		t.Fatal("slow worker blocked game")
	}
	w.Stop()
	w.Stop()
	close(gate)
	select {
	case <-w.Done():
	case <-time.After(3 * time.Second):
		t.Fatal("waiting on abandoned consumer")
	}
	if w.TrySubmit(3) || w.Collect(func(r Result[int, int]) {
		if r.Job != 1 || r.Value != 1 || r.Err != nil {
			t.Fatal(r)
		}
	}) != 1 {
		t.Fatal("lost job")
	}
}

func TestLateResultAfterReuse(t *testing.T) {
	slots, err := NewSlots[int](0, 1)
	if err != nil {
		t.Fatal(err)
	}
	old, ok := slots.Acquire(10)
	if !ok {
		t.Fatal("missing original session")
	}
	w, err := NewWorkers(t.Context(), 1, 1, 1, 1, func(context.Context, Handle[int]) (int, error) {
		return 11, nil
	})
	if err != nil {
		t.Fatal(err)
	}
	defer w.Stop()
	if !w.TrySubmit(old) || !slots.Release(old) {
		t.Fatal("failed to retire session")
	}
	current, ok := slots.Acquire(20)
	if !ok || current.Number() != old.Number() {
		t.Fatal("slot was not reused")
	}
	w.Stop()
	select {
	case <-w.Done():
	case <-time.After(3 * time.Second):
		t.Fatal("worker did not stop")
	}
	if w.Collect(func(r Result[Handle[int], int]) {
		if r.Err != nil || r.Job != old || r.Value != 11 {
			t.Fatal("lost original result")
		}
		if state, live := slots.Lookup(r.Job); live {
			*state = r.Value
		}
	}) != 1 {
		t.Fatal("missing late result")
	}
	if state, live := slots.Lookup(current); !live || *state != 20 {
		t.Fatal("late result changed new session")
	}
}

func TestCancelWorker(t *testing.T) {
	ctx, cancel := context.WithCancel(t.Context())
	defer cancel()
	w, err := NewWorkers(ctx, 1, 2, 2, 2, func(ctx context.Context, n int) (int, error) {
		<-ctx.Done()
		return 0, ctx.Err()
	})
	if err != nil || !w.TrySubmit(1) || !w.TrySubmit(2) {
		t.Fatal("cannot submit")
	}
	cancel()
	select {
	case <-w.Done():
	case <-time.After(3 * time.Second):
		t.Fatal("worker did not stop")
	}
	if w.Collect(func(r Result[int, int]) {
		if !errors.Is(r.Err, context.Canceled) {
			t.Fatal("missing cancellation")
		}
	}) != 2 {
		t.Fatal("lost cancelled jobs")
	}
}
