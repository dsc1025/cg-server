package game

import (
	"context"
	"errors"
	"sync"
	"sync/atomic"
)

type Result[J, R any] struct {
	Task       uint64
	Generation uint64
	Job        J
	Value      R
	Err        error
}

// Workers reserves a result slot for every accepted job, including jobs in flight.
type Workers[J, R any] struct {
	next    atomic.Uint64
	unsafe  atomic.Bool
	mu      sync.RWMutex
	stopped bool
	jobs    chan Result[J, R]
	credits chan struct{}
	results *Queue[Result[J, R]]
	done    chan struct{}
	cancel  <-chan struct{}
}

func NewWorkers[J, R any](ctx context.Context, count, pending, outstanding, budget int,
	work func(context.Context, J) (R, error)) (*Workers[J, R], error) {
	if ctx == nil || count <= 0 || pending <= 0 || work == nil {
		return nil, errors.New("invalid worker configuration")
	}
	results, err := NewQueue[Result[J, R]](outstanding, budget)
	if err != nil {
		return nil, err
	}
	w := &Workers[J, R]{
		jobs:    make(chan Result[J, R], pending),
		credits: make(chan struct{}, outstanding),
		results: results,
		done:    make(chan struct{}),
		cancel:  ctx.Done(),
	}
	var group sync.WaitGroup
	for range count {
		group.Go(func() {
			for job := range w.jobs {
				if w.unsafe.Load() {
					job.Err = ErrWriteStopped
				} else {
					r := execute(ctx, job.Job, work)
					job.Value, job.Err = r.Value, r.Err
					if errors.Is(job.Err, ErrOutcomeUnknown) {
						w.unsafe.Store(true)
						w.Stop()
					}
				}
				results.items <- job
			}
		})
	}
	stopWatch := make(chan struct{})
	watchDone := make(chan struct{})
	go func() {
		defer close(watchDone)
		select {
		case <-ctx.Done():
			w.Stop()
		case <-stopWatch:
		}
	}()
	go func() {
		group.Wait()
		close(stopWatch)
		<-watchDone
		close(w.done)
	}()
	return w, nil
}

func execute[J, R any](ctx context.Context, job J, work func(context.Context, J) (R, error)) (r Result[J, R]) {
	r.Job = job
	defer func() {
		if v := recover(); v != nil {
			r.Err = &Failure{InternalFailure, "worker", ErrOutcomeUnknown}
		}
	}()
	if r.Err = ctx.Err(); r.Err == nil {
		r.Value, r.Err = work(ctx, job)
	}
	return r
}

func (w *Workers[J, R]) TrySubmit(job J) bool {
	return w.TrySubmitSession(0, job)
}
func (w *Workers[J, R]) TrySubmitSession(generation uint64, job J) bool {
	if !w.mu.TryRLock() {
		return false
	}
	defer w.mu.RUnlock()
	if w.stopped || w.unsafe.Load() {
		return false
	}
	select {
	case <-w.cancel:
		return false
	default:
	}
	select {
	case w.credits <- struct{}{}:
	default:
		return false
	}
	select {
	case w.jobs <- Result[J, R]{Task: w.next.Add(1), Generation: generation, Job: job}:
		return true
	default:
		<-w.credits
		return false
	}
}

// Collect runs only on the owner. Failed jobs return to it for retry or cleanup.
func (w *Workers[J, R]) Collect(apply func(Result[J, R])) int {
	return w.results.Consume(func(r Result[J, R]) {
		<-w.credits
		apply(r)
	})
}

// Stop seals the input without cancelling accepted jobs. After Done, collect remaining results.
func (w *Workers[J, R]) Stop() {
	w.mu.Lock()
	defer w.mu.Unlock()
	if !w.stopped {
		w.stopped = true
		close(w.jobs)
	}
}

func (w *Workers[J, R]) Done() <-chan struct{} { return w.done }
