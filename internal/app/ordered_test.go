package app

import (
	"context"
	"errors"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/storage"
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
