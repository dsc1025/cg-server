package app

import (
	"context"
	"errors"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/storage"
	"strconv"
	"testing"
	"time"
)

func drainUntil(t *testing.T, q *ordered, ready func() bool) {
	t.Helper()
	until := time.Now().Add(3 * time.Second)
	for !ready() {
		q.collect()
		if time.Now().After(until) {
			t.Fatal("timeout")
		}
		time.Sleep(time.Millisecond)
	}
}
func testOrdered(t *testing.T, n int) *ordered {
	q, e := newOrdered(t.Context(), 2, n)
	if e != nil {
		t.Fatal(e)
	}
	t.Cleanup(func() { q.pool.Stop(); <-q.pool.Done() })
	return q
}
func TestOrderedRoundBudget(t *testing.T) {
	for _, count := range []int{99, 100, 101} {
		t.Run(strconv.Itoa(count), func(t *testing.T) {
			q := testOrdered(t, count)
			for i := 0; i < count; i++ {
				q.submit(orderedJob{kind: jobSAVE, key: character.Key{Account: character.AccountID(strconv.Itoa(i))}, work: func(context.Context) error {
					if i%2 == 0 {
						return errors.New("temporary")
					}
					return nil
				}})
			}
			q.pool.Stop()
			<-q.pool.Done()
			if n := q.collectRound(true); n != min(100, count) {
				t.Fatal(n)
			}
			if n := q.collectRound(true); n != max(0, count-100) {
				t.Fatal(n)
			}
			if len(q.pending) != (count+1)/2 {
				t.Fatal(len(q.pending))
			}
			for _, p := range q.pending {
				if p.phase != waiting {
					t.Fatal(p.phase)
				}
			}
		})
	}
}

func TestOrdered(t *testing.T) {
	q := testOrdered(t, 5)
	a, b := character.Key{Account: "a"}, character.Key{Account: "b"}
	events := make(chan string, 10)
	block := make(chan struct{})
	once := true
	head := q.submit(orderedJob{kind: jobCHECKPOINT, key: a, work: func(ctx context.Context) error {
		if once {
			once = false
			select {
			case <-block:
			case <-ctx.Done():
				return ctx.Err()
			}
			return errors.New("retry")
		}
		events <- "checkpoint"
		return nil
	}})
	push := func(k character.Key, j jobKind, label string) {
		q.submit(orderedJob{kind: j, key: k, work: func(context.Context) error { events <- label; return nil }})
	}
	push(a, jobSAVE, "save")
	push(a, jobDELETE, "delete")
	push(b, jobSAVE, "other")
	drainUntil(t, q, func() bool { return len(q.pending) == 3 })
	close(block)
	drainUntil(t, q, func() bool { return head.phase == retryable })
	if len(events) != 1 || !q.retry(head) {
		t.Fatal("overtake")
	}
	drainUntil(t, q, func() bool { return len(q.pending) == 0 })
	for _, want := range []string{"other", "checkpoint", "save", "delete"} {
		if len(events) == 0 || <-events != want {
			t.Fatal(want)
		}
	}
}
func TestDrainRetriesDisconnectedSelection(t *testing.T) {
	q := testOrdered(t, 2)
	key := character.Key{Account: "a"}
	attempts := 0
	applied := false
	q.submit(orderedJob{kind: jobSELECT, key: key, work: func(context.Context) error { return nil },
		stale: func() bool { return true }, done: func(error) { applied = true },
		unlock: func(context.Context) error {
			attempts++
			if attempts < 5 {
				return errors.New("temporary")
			}
			return nil
		}})
	next := 0
	q.submit(orderedJob{kind: jobDELETE, key: key, work: func(context.Context) error { next = attempts; return nil }})
	ctx, cancel := context.WithTimeout(t.Context(), 3*time.Second)
	defer cancel()
	p := persistence{queue: q}
	if err := p.drain(ctx); err != nil {
		t.Fatal(err)
	}
	if applied || attempts != 5 || next != 5 || len(q.pending) != 0 {
		t.Fatal(applied, attempts, next, len(q.pending))
	}
}

func TestStaleBarrier(t *testing.T) {
	q := testOrdered(t, 2)
	a := character.Key{Account: "a"}
	var calls int
	p := q.submit(orderedJob{kind: jobSELECT, key: a, work: func(context.Context) error { return nil }, stale: func() bool { return true }, unlock: func(context.Context) error { calls++; return storage.ErrUncertain }})
	q.submit(orderedJob{kind: jobDELETE, key: a, work: func(context.Context) error { calls++; return nil }})
	drainUntil(t, q, func() bool { return p.phase == uncertain })
	if q.retry(p) || q.reconcile(p, func() (bool, error) { return false, storage.ErrUncertain }) || calls != 1 {
		t.Fatal("unsafe replay")
	}
	if !q.reconcile(p, func() (bool, error) { return true, nil }) {
		t.Fatal("resolve")
	}
	drainUntil(t, q, func() bool { return len(q.pending) == 0 })
	if calls != 2 {
		t.Fatal(calls)
	}
}
