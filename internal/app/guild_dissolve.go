package app

import (
	"context"
	"fmt"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/storage"
)

func (s *server) loadGuildReviews(rows []storage.Review) {
	s.guildReviews = make(map[int32]storage.Review)
	for _, r := range rows {
		if r.Operation > 0 && r.GlobalID >= 0 && r.GlobalID/1000000 == s.cfg.setup.Numbers["servernumber"] && s.guildReviews[r.GlobalID].Operation < r.Operation {
			s.guildReviews[r.GlobalID] = r
		}
	}
	s.recheckGuildReviews()
}

func (s *server) recheckGuildReviews() {
	s.reviewQueue = nil
	for _, r := range s.guildReviews {
		if r.Status == storage.ReviewPending {
			s.reviewQueue = append(s.reviewQueue, r)
		}
	}
}

func (s *server) pollGuildReview() {
	if s.reviewRunning || len(s.reviewQueue) == 0 {
		return
	}
	r := s.reviewQueue[0]
	if s.guildReviews[r.GlobalID] != r {
		s.reviewQueue = s.reviewQueue[1:]
		return
	}
	db := s.guildDB
	active := s.guilds[r.GlobalID%1000000] != nil
	var status int32
	job := s.saves.queue.submit(orderedJob{kind: jobGUILD_REVIEW, work: func(ctx context.Context) error {
		ctx, cancel := context.WithTimeout(ctx, 30*time.Second)
		defer cancel()
		next := r
		if active {
			next.Status = storage.ReviewConflict
		} else {
			result, err := db.CheckGuildReview(ctx, r)
			if err != nil || result == storage.ReviewPending {
				return err
			}
			next.Status = result
		}
		var err error
		status, err = db.FinishReview(ctx, next)
		return err
	}, done: func(err error) {
		s.reviewRunning = false
		if err != nil {
			s.cfg.events.print("[家族] 解散流水 %d 核对失败：%v", r.Operation, err)
			return
		}
		if s.guildReviews[r.GlobalID] != r || status == storage.ReviewPending {
			return
		}
		r.Status = status
		s.guildReviews[r.GlobalID] = r
	}})
	if job != nil {
		s.reviewRunning = true
		s.reviewQueue = s.reviewQueue[1:]
	}
}

func (s *server) beginDissolution(g *storage.Guild, report func(bool)) bool {
	if g == nil || s.guilds[g.ID] != g || s.guildUpdates[g.ID] != nil || s.guildDB == nil || s.saves == nil || s.saves.queue == nil {
		return false
	}
	server := s.cfg.setup.Numbers["servernumber"]
	review, ok := storage.NewGuildReview(server, g.ID, g.LastAccess)
	if !ok || server != g.Server {
		return false
	}
	if old := s.guildReviews[review.GlobalID]; old.Operation > 0 && old.Status != storage.ReviewMatched {
		return false
	}
	if s.guildUpdates == nil {
		s.guildUpdates = map[int32]*pendingJob{}
	}
	accounts := make([]character.AccountID, 0, len(g.Members))
	for _, m := range g.Members {
		accounts = append(accounts, m.Key.Account)
	}
	for _, v := range s.saves.players {
		if v.login.State.GuildID == g.ID && v.guildWrite != nil {
			return false
		}
	}
	db, leader := s.guildDB, g.Leader
	var result storage.Review
	var job *pendingJob
	job = s.saves.queue.submit(orderedJob{kind: jobGUILD_DISSOLVE, key: leader, accounts: accounts, work: func(ctx context.Context) error {
		var err error
		result, err = db.DissolveGuild(ctx, review, leader)
		return err
	}, done: func(err error) {
		if s.guildUpdates[g.ID] != job {
			return
		}
		delete(s.guildUpdates, g.ID)
		success := err == nil && result.Operation > 0 && result.GlobalID == review.GlobalID && result.LastAccess == review.LastAccess && s.guilds[g.ID] == g
		for sid, v := range s.saves.players {
			if v.guildWrite == job {
				v.guildWrite = nil
			}
			if !success || v.login.State.GuildID != g.ID {
				continue
			}
			if snap, ok := s.saves.pending[sid]; ok {
				s.saves.pending[sid] = snap.WithGuildChange(storage.GuildChange{Member: v.lock.Key, After: -1})
			}
			clearMembership(&v.login.State)
			v.guildName, v.guildTitle = "", ""
			p := s.links[sid.Slot]
			if s.observer(p) == v {
				s.refreshGuildPlayer(p, v)
				s.sendSelection(p, []byte(Numbers("frQp", g.ID)+s.mailNotice(1466, "")+s.mailNotice(1469, "")))
			}
		}
		if success {
			delete(s.guilds, g.ID)
			if s.world != nil {
				if slots := s.world.GuildGuardians[g.ID]; slots != nil {
					clear(slots[:])
				}
				delete(s.world.GuildGuardians, g.ID)
			}
			if s.guildReviews == nil {
				s.guildReviews = map[int32]storage.Review{}
			}
			s.guildReviews[result.GlobalID] = result
			s.reviewQueue = append(s.reviewQueue, result)
		} else {
			s.cfg.events.print("[家族] 解散失败 id=%d err=%v", g.ID, err)
		}
		if report != nil {
			report(success)
		}
	}})
	if job == nil {
		return false
	}
	s.guildUpdates[g.ID] = job
	for _, v := range s.saves.players {
		if v.login.State.GuildID == g.ID {
			v.guildWrite = job
		}
	}
	return true
}

func (s *server) receiveGuildDissolution(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry {
		return handled, nil
	}
	g, m := s.membership(v)
	if m != nil && m.Title == 0 && m.Key == g.Leader && g.ID == protocol.Integer(protocol.Field(q.fields, 1)) {
		s.beginDissolution(g, nil)
	}
	return handled, nil
}

func (c *gmCall) delGuild() string {
	s, p, v := c.s, c.p, c.v
	id := v.login.State.GuildID
	if c.args != "" {
		n, ok := gmNumber(c.args)
		if !ok {
			return c.invalid()
		}
		id = n
	}
	c.target = fmt.Sprintf("guild=%d", id)
	g := s.guilds[id]
	if g == nil {
		return c.fail("guild not found")
	}
	if j := s.guildUpdates[id]; j != nil && j.job.kind == jobGUILD_DISSOLVE {
		return textPacket("Zd", fmt.Sprintf("Guild %d dissolution already queued.", id))
	}
	if !s.beginDissolution(g, func(success bool) {
		if s.observer(p) != v {
			return
		}
		status := "dissolution failed"
		if success {
			status = "dissolved"
		}
		s.sendSelection(p, []byte(textPacket("Zd", fmt.Sprintf("Guild %d: %s.", id, status))))
	}) {
		return c.fail("guild dissolution unavailable")
	}
	c.result = "queued"
	return textPacket("Zd", fmt.Sprintf("Guild %d dissolution queued.", id))
}
