package app

import (
	"context"
	"errors"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/storage"
	"slices"
)

type operation func(context.Context) error
type orderedJob struct {
	kind   jobKind
	key    character.Key
	work   operation
	stale  func() bool
	unlock operation
	done   func(error)
}
type attempt uint8

const (
	waiting attempt = iota
	running
	retryable
	uncertain
)

type pendingJob struct {
	job     orderedJob
	phase   attempt
	failure error
}
type ordered struct {
	pool    *game.Workers[*pendingJob, struct{}]
	pending []*pendingJob
	limit   int
}

func newOrdered(ctx context.Context, count, limit int) (*ordered, error) {
	pool, e := game.NewWorkers(ctx, count, limit, limit, game.CompletionBudget, func(ctx context.Context, p *pendingJob) (struct{}, error) { return struct{}{}, p.job.work(ctx) })
	if e != nil {
		return nil, e
	}
	return &ordered{pool: pool, limit: limit}, nil
}
func (q *ordered) submit(j orderedJob) *pendingJob {
	switch j.kind {
	case jobSELECT:
		if j.stale == nil || j.unlock == nil {
			return nil
		}
	case jobSAVE, jobCHECKPOINT, jobDELETE, jobCREATE_GUILD, jobUNLOCK_SELECTION:
	default:
		return nil
	}
	if len(q.pending) >= q.limit || j.key.Account == "" || j.work == nil {
		return nil
	}
	p := &pendingJob{job: j}
	q.pending = append(q.pending, p)
	q.dispatch()
	return p
}

// A failed head stays in place. Other accounts can continue independently.
func (q *ordered) dispatch() {
	seen := make(map[character.AccountID]bool)
	for _, p := range q.pending {
		a := p.job.key.Account
		if seen[a] {
			continue
		}
		seen[a] = true
		if p.phase == waiting && q.pool.TrySubmit(p) {
			p.phase = running
		}
	}
}
func (q *ordered) complete(p *pendingJob, e error) {
	p.failure = e
	j := p.job
	if errors.Is(e, storage.ErrUncertain) || errors.Is(e, game.ErrOutcomeUnknown) {
		p.phase = uncertain
		return
	}
	if j.kind == jobSELECT && e == nil && j.stale() {
		p.job = orderedJob{kind: jobUNLOCK_SELECTION, key: j.key, work: j.unlock}
		p.phase = waiting
		return
	}
	if e != nil && (j.kind == jobCHECKPOINT || j.kind == jobSAVE || j.kind == jobUNLOCK_SELECTION) {
		p.phase = retryable
		return
	}
	idx := slices.Index(q.pending, p)
	q.pending = slices.Delete(q.pending, idx, idx+1)
	if j.done != nil {
		j.done(e)
	}
}
func (q *ordered) collect() int {
	n := q.pool.Collect(func(r game.Result[*pendingJob, struct{}]) { q.complete(r.Job, r.Err) })
	q.dispatch()
	return n
}
func (q *ordered) retry(p *pendingJob) bool {
	if p == nil || p.phase != retryable || !slices.Contains(q.pending, p) {
		return false
	}
	p.phase = waiting
	q.dispatch()
	return true
}

// Reconciliation must establish the previous commit outcome before any replay.
func (q *ordered) reconcile(p *pendingJob, check func() (bool, error)) bool {
	if p == nil || p.phase != uncertain || check == nil || !slices.Contains(q.pending, p) {
		return false
	}
	committed, e := check()
	if e != nil {
		return false
	}
	if committed {
		q.complete(p, nil)
	} else {
		p.phase = retryable
	}
	q.dispatch()
	return true
}
