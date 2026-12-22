package app

import (
	"context"
	"errors"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/session"
	"github.com/dsc1025/cg-server/internal/storage"
	"time"
)

type writer interface {
	Checkpoint(context.Context, storage.Lock, storage.Snapshot, storage.Limits) error
	Save(context.Context, storage.Lock, storage.Snapshot, storage.Limits) error
}
type player struct {
	shortcuts            shortcutState
	following, companion partyCandidate
	guildInvite          *guildInvitation
	guildTargets         []partyCandidate
	guildWrite           *pendingJob
	houseSave            *game.HouseSave
	dialogue             npcDialogue
	vars                 eventVariables
	walk                 walkState
	regionPoint          resource.Point
	techAreas            map[int32]techArea

	displaySlot            int
	inventoryPage          int
	bankPage               int
	targets                []itemTarget
	targetItem             *character.Item
	profileCard            *character.Item
	shovel                 *character.Item
	profileID              int32
	periodicTime           int32
	trade                  tradeState
	battle                 game.Handle[game.BattleRuntime]
	duel                   *duelBackup
	battleChoices          []battleChoice
	ringWatch              bool
	battleReturn           int
	battleLevelUp          bool
	battlePetLevels        [5]*character.Pet
	action, parameter      int32
	petFrame, petDirection int32
	guildName, guildTitle  string
	channels               chatChannels
	profile                playerProfile
	cardTargets            []partyCandidate
	stallID                int32
	stall                  *stallListing
	browse                 stallTarget
	lastStall, lastBrowse  uint32
	entryNotice            string
	area                   resource.EncounterArea
	effectMask             uint32
	world                  *game.World
	presence               *game.Presence
	accountCtx             context.Context
	stopAccount            context.CancelFunc
	lock                   storage.Lock
	limits                 storage.Limits
	login                  character.Login
	timers                 character.Timers
	position               positionRules
	petEat                 [5]int32
	options                [2]int32
	trial                  int32
	resolved               int
	bundle                 storage.Bundle
	unavailable            bool
	checkpoint             *pendingJob
}
type persistence struct {
	instanceLost <-chan error
	houseNotice  func(game.Handle[game.Object], bool)
	leaving      func(session.ID, *player)
	returned     func(session.ID, character.Key)
	db           writer
	table        *session.Table
	queue        *ordered
	pending      map[session.ID]storage.Snapshot
	players      map[session.ID]*player
}

func (p *persistence) checkpoint(id session.ID) bool {
	e := p.table.Find(id)
	v := p.players[id]
	if e == nil || e.Closing || v == nil || !e.Owns(v.lock.Key) || v.login.State.WhichType != 1 {
		return false
	}
	if v.checkpoint != nil || v.guildWrite != nil || v.unavailable {
		return true
	}
	lock, limits := v.lock, v.limits
	if v.bundle.Validate(lock.Key, limits) != nil {
		return false
	}
	snap, err := v.snapshot(e, false, time.Now())
	if err != nil {
		return false
	}
	db := p.db
	sequence := v.walk.sequence
	v.checkpoint = p.queue.submit(orderedJob{kind: jobCHECKPOINT, key: lock.Key, work: func(ctx context.Context) error { return db.Checkpoint(ctx, lock, snap, limits) }, done: func(err error) {
		if p.players[id] == v {
			v.checkpoint = nil
			if v.walk.sequence != sequence && e.Owns(lock.Key) && !e.Closing && !p.checkpoint(id) {
				e.Closing = true
			}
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
		snap, err = v.snapshot(e, true, time.Now())
		if err != nil {
			return false
		}
		if p.pending == nil {
			p.pending = make(map[session.ID]storage.Snapshot)
		}
		p.pending[id] = snap
	}
	if v.presence != nil {
		if p.leaving != nil {
			p.leaving(id, v)
		}
		if !v.world.Leave(v.presence) {
			return false
		}
		v.walk = walkState{}
		v.presence = nil
	}
	if v.stopAccount != nil {
		v.stopAccount()
	}
	if v.guildWrite != nil {
		return false
	}
	job := p.queue.submit(orderedJob{kind: jobSAVE, key: lock.Key, work: func(ctx context.Context) error { return db.Save(ctx, lock, snap, limits) }, done: func(err error) {
		if err == nil {
			v.houseSave.Finish(true, p.houseNotice)
			p.queue.events.print("[存档] 会话 %d，角色编号 %d，离线存档完成", id.Serial, lock.Key.Registration)
		}
		if p.table.Saved(id, lock.Key, err == nil) && p.returned != nil {
			p.returned(id, lock.Key)
		}
	}})
	if job == nil {
		return false
	}
	delete(p.players, id)
	delete(p.pending, id)
	return true
}
func (p *persistence) results(game.Tick) error {
	left := game.CompletionBudget - p.queue.collectRound(true)
	for id := range p.pending {
		if left == 0 {
			break
		}
		p.save(id)
		left--
	}
	return nil
}

func (p *persistence) drain(ctx context.Context) error {
	select {
	case err := <-p.instanceLost:
		return err
	case <-ctx.Done():
		return ctx.Err()
	default:
	}
	var failed error
	for id := range p.players {
		p.table.Disconnect(id, false)
		if !p.save(id) {
			if _, ok := p.pending[id]; !ok {
				failed = storage.ErrConflict
			}
		}
	}
	ticker := time.NewTicker(time.Millisecond * 5)
	defer ticker.Stop()
	for len(p.queue.pending) > 0 || len(p.pending) > 0 {
		select {
		case err := <-p.instanceLost:
			return err
		case <-ctx.Done():
			return ctx.Err()
		case now := <-ticker.C:
			idle := len(p.queue.pending) == 0
			p.results(game.Tick{Wall: now})
			if idle && len(p.queue.pending) == 0 && len(p.pending) != 0 {
				return storage.ErrConflict
			}
			for _, job := range p.queue.pending {
				if job.phase == uncertain || job.phase == retryable && errors.Is(job.failure, storage.ErrConflict) {
					return job.failure
				}
			}
		}
	}
	return failed
}
