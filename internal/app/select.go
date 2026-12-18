package app

import (
	"context"
	"errors"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
	"github.com/dsc1025/cg-server/internal/storage"
	"time"
)

type characterLoader interface {
	SelectCharacter(context.Context, storage.Lock, string, int32, int) (storage.Selected, error)
	UnlockSelection(context.Context, storage.Lock) error
}
type selectionReady func(*link, storage.Selected, [2]int32) bool

func (s *server) checkLock(server, account string) {
	u := s.upstream
	if u == nil {
		return
	}
	p := s.links[u.id.Slot]
	if p != nil && p.entry.ID == u.id && p.entry.Upstream {
		p.peer.Queue(u.check(server, account))
	}
}
func (s *server) selectCharacter(db characterLoader, ready selectionReady) handler {
	return func(q request) (outcome, []byte) {
		e, id := q.entry, q.entry.ID
		p := s.links[id.Slot]
		failure := []byte("hPUd failed load\\Sfailed \n")
		if p == nil || p.entry != e || s.table.Find(id) != e || ready == nil {
			return handled, failure
		}
		if !e.Select(protocol.Integer(protocol.Field(q.fields, 1))) {
			return failed, nil
		}
		options := [2]int32{protocol.Integer(protocol.Field(q.fields, 2)), protocol.Integer(protocol.Field(q.fields, 3))}
		key := e.Owner()
		ip, limit := p.ip, s.cfg.primary.Integer("loginnum", 5)
		skills := int(s.cfg.primary.Rules(s.cfg.setup).SkillSlots)
		lock := storage.Lock{Key: key, Server: s.cfg.setup.Text["gameservname"]}
		var result storage.Selected
		stale := func() bool {
			return s.draining || s.links[id.Slot] != p || s.table.Find(id) != e || e.Closing || e.Phase() != session.Loading || e.Owner() != key
		}
		j := orderedJob{kind: jobSELECT, key: key, ip: ip, work: func(ctx context.Context) error {
			now := time.Now().Unix()
			if now < 0 || now > 1<<31-1 {
				return storage.ErrConflict
			}
			lock.LoginTime = int32(now)
			var err error
			result, err = db.SelectCharacter(ctx, lock, ip, limit, skills)
			return err
		}, stale: stale, unlock: func(ctx context.Context) error { return db.UnlockSelection(ctx, lock) },
			accept: func() bool {
				locked := s.table.OnlineElsewhere(e)
				if !locked && result.Lock == lock && ready(p, result, options) {
					return true
				}
				s.table.Loaded(id, key, false)
				if locked {
					failure = []byte("hPUd failed locked \n")
				}
				s.sendSelection(p, failure)
				return false
			}, done: func(err error) {
				if err == nil || stale() {
					return
				}
				s.table.Loaded(id, key, false)
				var held storage.AccountLocked
				if errors.As(err, &held) || errors.Is(err, storage.ErrIPLimit) {
					s.checkLock(held.Server, string(key.Account))
					failure = []byte("hPUd failed locked \n")
				}
				s.sendSelection(p, failure)
			}}
		if s.saves.queue.submit(j) == nil {
			s.table.Loaded(id, key, false)
			return handled, failure
		}
		return handled, nil
	}
}
