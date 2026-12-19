package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
)

// startup_runtime.c supplies points and randomness only. Daily and battle
// callbacks must be present before the corresponding gate can run.
type loginGateContext struct {
	daily        *character.Timers
	battleExit   func(session.ID, *player, bool) bool
	dailyUpdated func(*player, int32)
	goldRank     func(*player) bool
	save         func(session.ID) bool
}

func (s *server) receiveLoginGate(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry {
		return handled, nil
	}
	status, out, _ := s.performLoginGate(q, p, v)
	return status, out
}

func (s *server) performLoginGate(q request, p *link, v *player) (outcome, []byte, bool) {
	g := s.loginGate
	l := &v.login
	a := &l.State
	if a.GuildID != -1 && g.dailyUpdated == nil {
		return failed, nil, false
	}
	reply := func(ok, selected bool) (outcome, []byte, bool) {
		id := int32(617)
		if selected {
			id = 616
		}
		status := handled
		if !ok {
			status = failed
		}
		return status, []byte(s.mailNotice(id, "")), selected
	}
	inBattle := v.battle != (battleHandle{})
	if g.daily == nil || s.cfg.data.Travel.Points == nil || inBattle && g.battleExit == nil {
		return reply(true, false)
	}
	if inBattle {
		if !g.battleExit(q.entry.ID, v, true) {
			return failed, nil, false
		}
		v.battleReturn = 0
	}
	now := int32(q.now.Unix())
	a.UpdateFame(now)
	send := func(text string) {
		if text != "" {
			s.sendSelection(p, []byte(text))
		}
	}
	fever := func() { send(Numbers("MTg", a.FeverHaveTime, 0)) }
	timers := *g.daily
	timers.Fever = v.timers.Fever
	if timers.Stop(a, now) {
		v.timers.Fever = 0
		fever()
	}
	days := timers.Daily(a, q.now)
	fever()
	if days > 0 && g.dailyUpdated != nil {
		g.dailyUpdated(v, days)
	}
	l.SetBattleSubstitute(nil)
	send(s.dismount(p, v))
	for i, item := range l.Items {
		if item != nil && item.Fields[52] == 1 {
			send(s.dropItem(p, v, i, now, false))
		}
	}
	send(s.leaveParty(p, v))
	a.OtherFlags &^= 0x60
	ok := l.Recalculate(s.cfg.data, s.cfg.primary) == nil
	if rec, err := s.playerRecord(v); err != nil {
		ok = false
	} else {
		s.nearbyPacket(p.recipient, nil, textPacket("nsY", rec))
	}
	for i := 0; i < 5; i++ {
		if pet := l.Pets[i]; pet != nil {
			pet.Flags &^= 1
			send(maskedNumbers("IsSy "+protocol.Number(int32(i)), 0x1000000, pet.Fields[70]))
		}
	}
	a.DataFlags1 &^= 16
	f := a.DataFlags1
	send(Numbers("SkBD", int32(f>>3&1|f>>2&0x3c|f>>4&64)))
	if f&4 != 0 && g.goldRank != nil && !g.goldRank(v) {
		ok = false
	}
	a.LastSaveTime = now
	save := g.save
	if save == nil {
		save = s.saves.checkpoint
	}
	if !save(q.entry.ID) {
		ok = false
	}
	dest := *a
	if !chooseLoginPoint(&dest, s.cfg.data.Travel.Points, s.itemRoll) {
		return reply(ok, false)
	}
	to := game.Cell{Map: dest.MapID, Floor: dest.Floor, X: dest.X, Y: dest.Y}
	if !s.transferPlayers(p, point(to), q.now, false, nil) {
		ok = false
	}
	return reply(ok, true)
}
