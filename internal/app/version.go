package app

import (
	"context"
	"fmt"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
	"strconv"
	"strings"
	"time"
)

type versionStore interface {
	SetTrial(context.Context, string, int32) error
	ResetProduct(context.Context, string) error
	Upgrade(context.Context, string, string, int32, int32) error
}

func (s *server) accountActor(e *session.Entry, allowed bool) *link {
	if !allowed || e == nil || s.draining || e.Closing || e.Phase() != session.Online || s.table.Find(e.ID) != e {
		return nil
	}
	p := s.links[e.ID.Slot]
	if p == nil || p.entry != e || !e.Owns(p.owner) || s.saves == nil {
		return nil
	}
	v := s.saves.players[e.ID]
	if v == nil || v.login.State.Debugger == 0 || v.login.State.CDKey != string(p.owner.Account) {
		return nil
	}
	return p
}
func (s *server) accountTask(p *link, cmd string, j orderedJob, reply func(error) string) string {
	e, id, actor := p.entry, p.entry.ID, p.owner
	v := s.saves.players[id]
	if v.accountCtx == nil {
		v.accountCtx, v.stopAccount = context.WithCancel(context.Background())
	}
	life, work := v.accountCtx, j.work
	valid := func() bool {
		return s.accountActor(e, true) == p && p.owner == actor && s.saves.players[id] == v
	}
	j.authorized = valid
	j.work = func(ctx context.Context) error {
		if err := life.Err(); err != nil {
			return err
		}
		bounded, cancel := context.WithTimeout(ctx, 10*time.Second)
		defer cancel()
		stop := context.AfterFunc(life, cancel)
		defer stop()
		return work(bounded)
	}
	complete := j.done
	j.done = func(err error) {
		if complete != nil {
			complete(err)
		}
		current := valid()
		result := "ok"
		if err != nil {
			result = "failed"
		}
		s.cfg.events.print("[GM] account=%q registration=%d serial=%d command=%s job=%s target=%q second=%q result=%s current=%t",
			actor.Account, actor.Registration, id.Serial, cmd, jobLabel(j.kind), j.key.Account, j.second, result, current)
		if !current {
			return
		}
		msg := reply(err)
		if j.kind == jobCDKEY_SEARCH || j.kind == jobISAO_SEARCH || j.kind == jobMOVE_CHARACTER {
			for _, line := range strings.Split(msg, "\n") {
				s.sendSelection(p, []byte("Zd "+protocol.Escape(line)+" \n"))
				if e.Closing {
					break
				}
			}
			return
		}
		s.sendSelection(p, []byte("zdr -1 "+protocol.Escape("P|"+msg)+" 0 0 \n"))
	}
	if s.saves.queue.submit(j) == nil {
		return "account queue unavailable"
	}
	return "queued"
}
func (s *server) versionTask(db versionStore, e *session.Entry, allowed bool, cmd string, args []string, at time.Time) string {
	p := s.accountActor(e, allowed)
	if p == nil {
		return ""
	}
	account := string(p.owner.Account)
	j := orderedJob{key: p.owner}
	var success, failure string
	switch cmd {
	case "settrial", "setversion":
		const usage = "expected account version 0-8"
		if len(args) != 1 {
			return usage
		}
		n, err := strconv.ParseUint(args[0], 10, 8)
		if err != nil || n > 8 {
			return usage
		}
		j.kind = jobSET_TRIAL
		j.work = func(ctx context.Context) error { return db.SetTrial(ctx, account, int32(n)) }
		success = fmt.Sprintf("Account TrialFlg saved: %d (next login).", n)
		failure = fmt.Sprintf("Failed to save account TrialFlg: %d.", n)
	case "verup":
		const usage = "usage: [verup 1|2|4|5 product-key]"
		if len(args) != 2 || len(args[1]) < 1 || len(args[1]) > 31 || strings.ContainsAny(args[1], " \\\x00\r\n") {
			return usage
		}
		mode, err := strconv.ParseUint(args[0], 10, 8)
		if err != nil || mode != 1 && mode != 2 && mode != 4 && mode != 5 {
			return usage
		}
		key := args[1]
		j.kind = jobVERUP
		j.work = func(ctx context.Context) error { return db.Upgrade(ctx, account, key, int32(mode), int32(at.Unix())) }
		success, failure = "Account upgraded (next login).", "Account upgrade failed."
	case "resetverupkey":
		if len(args) != 1 || len(args[0]) < 1 || len(args[0]) > 63 || strings.ContainsAny(args[0], " \x00\r\n") {
			return "usage: [resetverupkey product-key]"
		}
		key := args[0]
		j.kind = jobRESET_VERUP_KEY
		j.work = func(ctx context.Context) error { return db.ResetProduct(ctx, key) }
		success, failure = "Product key reset.", "Product key reset failed."
	default:
		return ""
	}
	return s.accountTask(p, cmd, j, func(err error) string {
		if err != nil {
			return failure
		}
		return success
	})
}
