package game

import (
	"bytes"
	"context"
	"errors"
	"strings"
	"testing"
	"time"
)

func TestFailureCause(t *testing.T) {
	want := errors.New("rejected")
	for _, kind := range []FailureKind{BusinessRejection, ProtocolFailure, StorageFailure, InternalFailure} {
		loop, err := NewLoop(time.Time{}, 0, map[Phase]Step{
			Results: func(Tick) error { return &Failure{kind, "apply", want} },
		})
		if err != nil {
			t.Fatal(err)
		}
		err = loop.Step(time.Time{})
		var failure *Failure
		if !errors.As(err, &failure) || failure.Kind != kind || !errors.Is(err, want) {
			t.Fatal("lost classification", err)
		}
	}
}

func TestWorkerPanic(t *testing.T) {
	r := execute(t.Context(), 1, func(context.Context, int) (int, error) {
		panic("unknown outcome")
	})
	var failure *Failure
	if r.Job != 1 || !errors.As(r.Err, &failure) || failure.Kind != InternalFailure {
		t.Fatal("lost failed job")
	}
}

func TestUnknownOutcome(t *testing.T) {
	gate := make(chan struct{})
	w, err := NewWorkers(t.Context(), 1, 2, 2, 2, func(ctx context.Context, v string) (int, error) {
		select {
		case <-gate:
			panic(v)
		case <-ctx.Done():
			return 0, ctx.Err()
		}
	})
	if err != nil {
		t.Fatal(err)
	}
	ok := w.TrySubmitSession(42, "password=secret") && w.TrySubmitSession(42, "token=123")
	close(gate)
	if !ok {
		t.Fatal("rejected")
	}
	select {
	case <-w.Done():
	case <-time.After(3 * time.Second):
		t.Fatal("still accepting writes")
	}
	var b bytes.Buffer
	if w.TrySubmit("more") || w.Collect(func(r Result[string, int]) {
		if r.Task == 1 && !errors.Is(r.Err, ErrOutcomeUnknown) || r.Task == 2 && !errors.Is(r.Err, ErrWriteStopped) {
			t.Fatal("unsafe continuation")
		}
		if err := r.LogFailure(&b); err != nil {
			t.Fatal(err)
		}
	}) != 2 {
		t.Fatal("lost work")
	}
	if !strings.Contains(b.String(), "generation=42 task=1 uncertain=true") || strings.Contains(b.String(), "secret") || strings.Contains(b.String(), "token") {
		t.Fatal("unsafe log")
	}
}
