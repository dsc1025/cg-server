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

const jobGuildChange jobKind = jobREGISTER + 1
const jobShortcut jobKind = jobGuildChange + 1

type orderedJob struct {
	accounts   []character.AccountID
	second     character.AccountID
	accept     func() bool
	authorized func() bool
	ip         string
	kind       jobKind
	key        character.Key
	work       operation
	stale      func() bool
	unlock     operation
	done       func(error)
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
	events  eventLog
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
	case jobShortcut, jobGuildChange, jobGUILD_DISSOLVE, jobGUILD_REVIEW:
	case jobAUTH, jobREGISTER, jobREGISTER_INFO:
		if j.ip == "" {
			return nil
		}
	case jobSELECT:
		if j.stale == nil || j.unlock == nil {
			return nil
		}
	case jobMOVE_CHARACTER:
		if j.second == "" || j.second == j.key.Account {
			return nil
		}
	case jobCDKEY_SEARCH, jobISAO_SEARCH, jobCHANGE_ISAO_ID, jobSET_TRIAL, jobRESET_VERUP_KEY, jobVERUP, jobLIST, jobCREATE, jobSAVE, jobCHECKPOINT, jobDELETE, jobGET_GUILD, jobCREATE_GUILD, jobUNLOCK_SELECTION:
	default:
		return nil
	}
	if len(q.pending) >= q.limit || (j.key.Account == "" && j.kind != jobREGISTER_INFO && j.kind != jobGUILD_REVIEW) || j.work == nil {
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
	ips := map[string]bool{}
	guildBusy := false
	for _, p := range q.pending {
		a := p.job.key.Account
		blocked := seen[a] || ips[p.job.ip] || seen[p.job.second]
		for _, account := range p.job.accounts {
			blocked = blocked || seen[account]
		}
		for _, account := range p.job.accounts {
			if account != "" {
				seen[account] = true
			}
		}
		if p.job.kind == jobCREATE_GUILD || p.job.kind == jobGET_GUILD || p.job.kind == jobGuildChange || p.job.kind == jobGUILD_DISSOLVE || p.job.kind == jobGUILD_REVIEW {
			blocked = blocked || guildBusy
			guildBusy = true
		}
		if p.job.second != "" {
			seen[p.job.second] = true
		}
		if a != "" {
			seen[a] = true
		}
		if p.job.ip != "" {
			ips[p.job.ip] = true
		}
		if blocked {
			continue
		}
		if p.phase == waiting && p.job.authorized != nil && !p.job.authorized() {
			p.job.work = func(context.Context) error { return context.Canceled }
		}
		if p.phase == waiting && q.pool.TrySubmit(p) {
			p.phase = running
		}
	}
}
func (q *ordered) complete(p *pendingJob, e error) {
	idx := slices.Index(q.pending, p)
	if idx < 0 {
		return
	}
	previous := p.failure
	p.failure = e
	j := p.job
	if errors.Is(e, storage.ErrUncertain) || errors.Is(e, game.ErrOutcomeUnknown) {
		q.events.print("[警告] 数据库任务 %s 结果未知，需核对后再处理", jobLabel(j.kind))
		p.phase = uncertain
		return
	}
	if j.kind == jobSELECT && e == nil && (j.stale() || j.accept != nil && !j.accept()) {
		p.job = orderedJob{kind: jobUNLOCK_SELECTION, key: j.key, ip: j.ip, work: j.unlock}
		p.phase = waiting
		return
	}
	if e != nil && (j.kind == jobCHECKPOINT || j.kind == jobSAVE || j.kind == jobUNLOCK_SELECTION) {
		if errors.Is(e, storage.ErrConflict) {
			q.events.print("[警告] %s，角色编号 %d，数据冲突，暂停自动重试", jobLabel(j.kind), j.key.Registration)
		} else if previous == nil {
			q.events.print("[警告] %s，角色编号 %d，失败，等待重试", jobLabel(j.kind), j.key.Registration)
		}
		p.phase = retryable
		return
	}
	if previous != nil && e == nil {
		q.events.print("[数据库] %s，角色编号 %d，任务已恢复", jobLabel(j.kind), j.key.Registration)
	}
	q.pending = slices.Delete(q.pending, idx, idx+1)
	if j.done != nil {
		j.done(e)
	}
}
func (q *ordered) collect() int {
	return q.collectRound(false)
}

func (q *ordered) collectRound(autoRetry bool) int {
	requeue := func(p *pendingJob) bool {
		if p.phase != retryable || errors.Is(p.failure, storage.ErrConflict) {
			return false
		}
		p.phase = waiting
		return true
	}
	n := q.pool.Collect(func(r game.Result[*pendingJob, struct{}]) {
		q.complete(r.Job, r.Err)
		if autoRetry {
			requeue(r.Job)
		}
	})
	if autoRetry {
		for _, p := range q.pending {
			if n >= game.CompletionBudget {
				break
			}
			if requeue(p) {
				n++
			}
		}
	}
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
