package app

import (
	"context"
	"errors"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/session"
	"github.com/dsc1025/cg-server/internal/storage"
	"time"
)

type writer interface {
	Checkpoint(context.Context, storage.Lock, storage.Snapshot, storage.Limits) error
	Save(context.Context, storage.Lock, storage.Snapshot, storage.Limits) error
}
type player struct {
	lock        storage.Lock
	limits      storage.Limits
	state       character.State
	bundle      storage.Bundle
	unavailable bool
	checkpoint  *pendingJob
}
type persistence struct {
	db        writer
	table     *session.Table
	queue     *ordered
	nextRetry time.Time
	pending   map[session.ID]storage.Snapshot
	players   map[session.ID]*player
}

func (p *persistence) checkpoint(id session.ID) bool {
	e := p.table.Find(id)
	v := p.players[id]
	if e == nil || e.Closing || v == nil || !e.Owns(v.lock.Key) || v.state.WhichType != 1 {
		return false
	}
	if v.checkpoint != nil || v.unavailable {
		return true
	}
	lock, limits := v.lock, v.limits
	if v.bundle.Validate(lock.Key, limits) != nil {
		return false
	}
	snap, err := v.bundle.Freeze(lock.Key, v.state)
	if err != nil {
		return false
	}
	db := p.db
	v.checkpoint = p.queue.submit(orderedJob{kind: jobCHECKPOINT, key: lock.Key, work: func(ctx context.Context) error { return db.Checkpoint(ctx, lock, snap, limits) }, done: func(err error) {
		if p.players[id] == v {
			v.checkpoint = nil
		}
	}})
	return v.checkpoint != nil
}

func (p *persistence) save(id session.ID) bool {
	e, v := p.table.Find(id), p.players[id]
	if e == nil || e.Phase() != session.Saving || v == nil || v.lock.Key != e.Owner() {
		return false
	}
	lock, limits, db := v.lock, v.limits, p.db
	snap, ok := p.pending[id]
	if !ok {
		if v.bundle.Validate(lock.Key, limits) != nil {
			return false
		}
		var err error
		snap, err = v.bundle.Freeze(lock.Key, v.state)
		if err != nil {
			return false
		}
		if p.pending == nil {
			p.pending = make(map[session.ID]storage.Snapshot)
		}
		p.pending[id] = snap
	}
	job := p.queue.submit(orderedJob{kind: jobSAVE, key: lock.Key, work: func(ctx context.Context) error { return db.Save(ctx, lock, snap, limits) }, done: func(err error) { p.table.Saved(id, lock.Key, err == nil) }})
	if job == nil {
		return false
	}
	delete(p.players, id)
	delete(p.pending, id)
	return true
}
func (p *persistence) results(t game.Tick) error {
	p.queue.collect()
	for id := range p.pending {
		p.save(id)
	}
	if !t.Wall.Before(p.nextRetry) {
		p.nextRetry = t.Wall.Add(time.Second)
		for _, j := range p.queue.pending {
			if j.phase == retryable && !errors.Is(j.failure, storage.ErrConflict) {
				p.queue.retry(j)
			}
		}
	}
	return nil
}

func (p *persistence) drain(ctx context.Context) error {
	for id := range p.players {
		p.table.Disconnect(id, false)
		if !p.save(id) {
			if _, ok := p.pending[id]; !ok {
				return storage.ErrConflict
			}
		}
	}
	ticker := time.NewTicker(time.Millisecond * 5)
	defer ticker.Stop()
	for len(p.queue.pending) > 0 || len(p.pending) > 0 {
		select {
		case <-ctx.Done():
			return ctx.Err()
		case now := <-ticker.C:
			p.results(game.Tick{Wall: now})
			for _, job := range p.queue.pending {
				if job.phase == uncertain || job.phase == retryable && errors.Is(job.failure, storage.ErrConflict) {
					return job.failure
				}
			}
		}
	}
	return nil
}
