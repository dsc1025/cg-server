package app

import (
	"fmt"
	"strings"

	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
)

func (s *server) returnBattle(p *link, v *player, now int32) (outcome, []byte) {
	if v.walk.battle || v.battle != (battleHandle{}) || v.battleReturn == 0 {
		return handled, nil
	}
	titles, ok := s.eventTitles(&v.login, 1)
	if !ok {
		return failed, nil
	}
	if titles != "" {
		titles += maskedNumbers("aPc", 0x10000000, v.login.State.IndexOfEqTitle)
	}
	selected := -1
	for i := 0; i < 5; i++ {
		if pet := v.login.Pets[i]; pet != nil && pet.Fields[70]&16 != 0 {
			selected = i
			break
		}
	}
	if selected >= 0 && v.displaySlot < 0 {
		v.petFrame, v.petDirection = -1, v.login.State.Dir
	}
	v.displaySlot = selected
	record, err := s.playerRecord(v)
	if err != nil {
		return failed, nil
	}
	visible, err := s.visiblePlayers(p.recipient)
	if err != nil {
		return failed, nil
	}
	name := ""
	if m := s.cfg.data.FindMap(battlePoint(v).Location); m != nil {
		name = m.Name
	}
	event := int32(40)
	switch v.battleReturn {
	case 2:
		event = 44
	case 3:
		event = 42
	}
	v.battleReturn = 0
	if titles != "" {
		s.sendSelection(p, []byte(titles))
	}
	if record != "" {
		s.nearbyPacket(p.recipient, nil, textPacket("nsY", record))
	}
	s.sendSelection(p, []byte(visible+textPacket("TeD", prepared(name, 255))))
	s.nearbyPacket(p.recipient, nil, v.parameterPacket(event, -1))
	ids := s.partyIDs(p, v)
	if v.walk.follower && len(ids) > 1 && v.login.State.DataFlags1&1 == 0 {
		leader := s.links[ids[0].Slot]
		if u := s.observer(leader); u != nil && leader.entry.ID == ids[0] && u.walk.battle {
			if !s.returnJoin(p, leader, u.battle) {
				return failed, nil
			}
		}
	}
	s.nearbyPacket(p.recipient, nil, v.injuryNotice())
	if len(ids) > 1 {
		s.returnRoster(ids)
	} else {
		s.returnLevel(p, v)
		if packet := v.injuryPacket(); packet != "" {
			s.nearbyPacket(p.recipient, nil, packet)
		}
		if selected >= 0 && v.battlePetLevels[selected] == v.login.Pets[selected] {
			s.nearbyPacket(p.recipient, nil, v.parameterPacket(49, 1))
			v.battlePetLevels[selected] = nil
		}
	}
	if v.walk.battle {
		return handled, nil
	}
	var active int32
	if v.timers.Active(&v.login.State, now, false) {
		active = 1
	}
	return handled, []byte(Numbers("MTg", v.login.State.FeverHaveTime, active))
}

func (s *server) returnLevel(p *link, v *player) {
	if v.battleLevelUp {
		v.battleLevelUp = false
	} else {
		i := int(v.login.State.DefaultPet)
		if !v.walk.riding || uint(i) >= 5 || v.battlePetLevels[i] == nil || v.battlePetLevels[i] != v.login.Pets[i] {
			return
		}
		v.battlePetLevels[i] = nil
	}
	s.nearbyPacket(p.recipient, nil, v.parameterPacket(47, 1))
}

func (s *server) returnRoster(ids []session.ID) {
	var roster strings.Builder
	for _, id := range ids {
		v := s.saves.players[id]
		if v == nil || v.presence == nil || v.walk.battle {
			return
		}
		a := &v.login.State
		fmt.Fprintf(&roster, "%s|%d|%d|%d|%d|", protocol.Number(int32(v.presence.Object.Number())), a.HP, v.login.Status.Values[0], a.ForcePoint, v.login.Status.Values[1])
	}
	packet := []byte(textPacket("TNT", roster.String()))
	for _, id := range ids {
		if q := s.links[id.Slot]; s.observer(q) != nil && q.entry.ID == id {
			s.sendSelection(q, packet)
		}
	}
	for _, id := range ids {
		if q := s.links[id.Slot]; s.observer(q) != nil && q.entry.ID == id {
			s.returnLevel(q, s.saves.players[id])
		}
	}
}

func (s *server) returnJoin(p, leader *link, h battleHandle) bool {
	b, ok := s.world.Battle(h)
	if !ok {
		return false
	}
	code := s.joinBattleTarget(p, leader)
	if code < 0 {
		return false
	}
	if code != 0 {
		msg := textPacket("Zd", s.cfg.messages[669])
		s.sendSelection(p, []byte(msg+Numbers("dAgg", 0, int32(b.Resource))+msg))
		return true
	}
	v := s.observer(p)
	if v == nil {
		return false
	}
	if s.cfg.setup.Numbers["battledebugmsg"] != 0 {
		packet := []byte(textPacket("Zd", fmt.Sprintf(s.cfg.messages[668], v.login.State.Name)))
		for side := range b.Roster {
			for i := 0; i < 5; i++ {
				if q, _ := s.battlePlayer(h, &b.Roster[side][i]); q != nil {
					s.sendSelection(q, packet)
				}
			}
		}
	}
	n := v.presence.Actor.Number()
	e := b.Entry(n)
	if e == nil {
		return false
	}
	for slot := 0; slot < 5; slot++ {
		if &b.Roster[e.Fields[1]][slot] != e {
			continue
		}
		scene := fmt.Sprintf("P|%X|40|%X", slot, b.JoinSkillMask(n, s.cfg.data))
		s.sendSelection(p, []byte(Numbers("dAgg", int32(b.Type), int32(b.Resource))+textPacket("LYIm", scene)))
		return true
	}
	return false
}
