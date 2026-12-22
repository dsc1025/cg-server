package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/session"
	"github.com/dsc1025/cg-server/internal/storage"
	"time"
)

func (s *server) enter(p *link, selected storage.Selected, options [2]int32) bool {
	e := p.entry
	id, key := e.ID, selected.Lock.Key
	if s.saves.players[id] != nil || s.table.Find(id) != e || e.Phase() != session.Loading || e.Owner() != key {
		return false
	}
	l, err := selected.DecodeLogin()
	if err != nil || l.Restore(s.cfg.data, s.cfg.primary) != nil {
		return false
	}
	at := time.Now()
	now := int32(at.Unix())
	n := s.cfg.setup.Numbers
	r := positionRules{s.cfg.data, n["servernumber"], uint32(n["timeoutsafetime"]), uint32(n["timeoutchecktime"]), s.itemRoll}
	a := &l.State
	a.Debugger = 0
	if s.registration.isDebugger(string(key.Account)) {
		a.Debugger = 1
	}
	s.restoreMembership(a, key)
	resolved, err := r.resolve(a, uint32(now), false)
	if err != nil {
		return false
	}
	m := r.data.FindMap(resource.Location{Group: int(a.MapID), Floor: uint32(a.Floor)})
	if m == nil || a.X < 0 || a.Y < 0 || int(a.X) >= m.Width || int(a.Y) >= m.Height {
		return false
	}
	a.InitializeFame(now)
	if l.UpdateLuck(uint32(now), s.luckRoll) != nil {
		return false
	}
	pages := max(1, min(9, s.cfg.primary.Integer("bankpage", 1)))
	a.MaxPoolItemHaveLimit, a.MaxPoolPetHaveLimit = pages*20, pages*5
	limits := selected.Limits
	limits.BankItems, limits.BankPets = int(pages*20), int(pages*5)
	if selected.Bundle.Validate(key, limits) != nil {
		return false
	}
	v := &player{lock: selected.Lock, limits: limits, bundle: selected.Bundle, position: r, options: options, trial: selected.Trial, resolved: resolved, timers: character.NewTimers(s.cfg.primary)}
	v.periodicTime = now
	v.timers.Eat = storage.EatDeadline(a.EatTime, uint32(now))
	for slot, pet := range l.Pets {
		v.petEat[slot] = storage.EatDeadline(pet.Fields[46], uint32(now))
		if pet.Fields[70] == 3 {
			pet.Fields[70] = 0
		}
	}
	v.login = *l
	s.guildDisplay(v)
	v.displayPet()
	v.world = s.world
	presence, ok := s.world.Enter(id, key, &v.login)
	if !ok {
		return false
	}
	v.presence = presence
	v.walk = walkState{sequence: 256, speed: 100}
	scene := session.Scene{Map: a.MapID, Floor: a.Floor, Generation: uint64(uint32(m.Sequence))}
	recipient := game.Recipient{ID: id, Scene: scene, X: a.X, Y: a.Y, Guild: a.GuildID, Team: -1, Battle: -1}
	packets, err := s.entryPackets(p, v, m, at, recipient)
	if err == nil {
		_, err = v.snapshot(e, false, at)
	}
	if err != nil {
		s.world.Leave(presence)
		return false
	}
	v.shortcuts.items = selected.Shortcuts
	s.sendSelection(p, packets)
	if !e.Closing {
		s.sendSelection(p, s.shortcutPacket(v, -1, 0))
	}
	if e.Closing || !s.table.Loaded(id, key, true) {
		s.world.Leave(presence)
		return false
	}
	if v.login.State.Debugger == 0 {
		s.guildTimeActive = true
	}
	e.ChangeScene(scene)
	p.owner = key
	p.recipient = recipient
	s.saves.players[id] = v
	if job := s.guildUpdates[v.login.State.GuildID]; job != nil && job.job.kind == jobGUILD_DISSOLVE {
		v.guildWrite = job
	}
	if g, _ := s.membership(v); g != nil {
		s.guildPresence(v, true, at)
		s.sendSelection(p, []byte(s.guildPackets(v)))
	}
	s.world.RestoreHouse(v.presence, &v.login, now, s.cfg.primary, s.fieldPetNotice)
	s.contactPresence(v, true)
	s.viewers(recipient, false, func(other *link, _ *player) {
		if other != p {
			s.sendSelection(other, []byte(v.entryNotice))
		}
	})
	v.entryNotice = ""
	s.cfg.events.print("[进入游戏] 会话 %d，角色编号 %d，地图 %d/%d，坐标 (%d,%d)", id.Serial, key.Registration, a.MapID, a.Floor, a.X, a.Y)
	return true
}

func (v *player) snapshot(e *session.Entry, logout bool, at time.Time) (storage.Snapshot, error) {
	owner := v
	login := &v.login
	if v.duel != nil {
		v = v.duelSnapshot(int32(at.Unix()))
		login = &v.login
	} else {
		login = game.RidingSnapshot(v.battle, login)
	}
	a := v.login.State
	if v.position.data == nil {
		return v.bundle.Freeze(v.lock.Key, a)
	}
	now := uint32(at.Unix())
	a.LastSaveTime = int32(now)
	if logout {
		a.DataFlags1 |= e.Flags & session.RecoveryFlag
		v.position.logout(&a, now, uint32(v.lock.LoginTime))
	}
	timers := v.timers
	timers.Logout(&a, int32(now))
	var remaining [5]int32
	for i, d := range v.petEat {
		remaining[i] = storage.EatRemaining(d, now)
	}
	var house *game.HouseSave
	if v.world != nil && v.presence != nil && a.HouseID > 0 {
		var ok bool
		login, house, ok = v.world.HouseSnapshot(v.presence, login, at.Unix(), logout)
		if !ok {
			return storage.Snapshot{}, storage.ErrConflict
		}
	}
	snap, err := v.bundle.LoginSnapshot(v.lock.Key, login, a, remaining)
	if err != nil {
		house.Finish(false, nil)
	} else if logout {
		owner.houseSave = house
	}
	return snap, err
}

func (s *server) logout(id session.ID, key character.Key) bool {
	e, v := s.table.Find(id), s.saves.players[id]
	if e == nil || !e.Owns(key) || v == nil || v.lock.Key != key || v.bundle.Validate(key, v.limits) != nil {
		return false
	}
	snap, err := v.snapshot(e, true, time.Now())
	if err != nil {
		return false
	}
	if !e.Logout() {
		v.houseSave.Finish(false, nil)
		return false
	}
	if s.saves.pending == nil {
		s.saves.pending = make(map[session.ID]storage.Snapshot)
	}
	s.cfg.events.print("[退出游戏] 会话 %d，角色编号 %d，准备存档", id.Serial, key.Registration)
	s.saves.pending[id] = snap
	s.saves.save(id)
	return true
}
func (s *server) returnToSelection(id session.ID, key character.Key) {
	p := s.links[id.Slot]
	if p == nil || p.entry.ID != id || s.table.Find(id) != p.entry || p.owner != key || p.entry.Closing {
		return
	}
	p.entry.ChangeScene(session.Scene{})
	p.owner = character.Key{}
	p.recipient = game.Recipient{ID: id}
	s.sendSelection(p, []byte("HMNy successful  \n"))
}
