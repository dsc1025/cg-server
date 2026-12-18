package app

import (
	"context"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/session"
)

type ticket struct {
	id    session.ID
	owner character.Key
	phase session.Phase
}
type taskRequest[J any] struct {
	ticket
	data J
}

// Only the main loop mutates pending or invokes finish. Workers receive detached data.
type tasks[J, R any] struct {
	pool    *game.Workers[taskRequest[J], R]
	pending map[session.ID]ticket
	table   *session.Table
}

func newTasks[J, R any](ctx context.Context, t *session.Table, count, capacity int, work func(context.Context, J) (R, error)) (*tasks[J, R], error) {
	w, err := game.NewWorkers(ctx, count, capacity, capacity, capacity, func(ctx context.Context, r taskRequest[J]) (R, error) { return work(ctx, r.data) })
	if err != nil {
		return nil, err
	}
	return &tasks[J, R]{w, make(map[session.ID]ticket), t}, nil
}
func (q *tasks[J, R]) submit(id session.ID, j J) bool {
	e := q.table.Find(id)
	if e == nil {
		return false
	}
	if _, busy := q.pending[id]; busy {
		return false
	}
	k := ticket{id, e.Owner(), e.Phase()}
	if !q.pool.TrySubmitSession(uint64(id.Serial), taskRequest[J]{k, j}) {
		return false
	}
	q.pending[id] = k
	return true
}

// A nil entry means cleanup only. Every accepted payload is returned exactly once.
func (q *tasks[J, R]) collect(finish func(*session.Entry, J, R, error)) int {
	return q.pool.Collect(func(r game.Result[taskRequest[J], R]) {
		k := r.Job.ticket
		e := q.table.Find(k.id)
		if q.pending[k.id] != k || e == nil || e.Owner() != k.owner || e.Phase() != k.phase || r.Generation != uint64(k.id.Serial) {
			e = nil
		}
		delete(q.pending, k.id)
		finish(e, r.Job.data, r.Value, r.Err)
	})
}
