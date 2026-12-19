package app

import (
	"fmt"
	"slices"

	"github.com/dsc1025/cg-server/internal/game"
)

func (s *server) bindBattleSkills(h battleHandle, b *game.BattleRuntime, n *game.BattleNotices) {
	rate := s.cfg.primary.Integer("battleskillexprate", 1)
	n.RewardParty = func(owner int) (int, bool) {
		p, v := s.battlePlayer(h, b.Entry(owner))
		if v == nil {
			return 0, false
		}
		leader, lv := s.partyLeader(partyCandidate{p.entry.ID, v.presence.Object})
		if lv == nil {
			return 0, false
		}
		count := 0
		for _, peer := range s.partyPeers(leader, lv) {
			if peer != nil {
				count++
			}
		}
		if count < 2 {
			return 0, false
		}
		return count, leader == p
	}
	n.SkillRate = &rate
	n.Mounted = func(owner int, grade, steps int32) bool {
		p, v := s.battlePlayer(h, b.Entry(owner))
		if v == nil || v.walk.riding {
			return false
		}
		s.sendSelection(p, []byte(s.startRiding(p, v, grade, steps, 0, b.Now)))
		return true
	}
	n.Dismount = func(owner int) bool {
		p, v := s.battlePlayer(h, b.Entry(owner))
		if v == nil || !v.walk.riding {
			return false
		}
		slot := int(v.login.State.DefaultPet)
		if uint(slot) >= 5 || v.login.RecalculatePet(slot, s.cfg.data, s.cfg.primary) != nil {
			return false
		}
		if packet := s.dismount(p, v); packet != "" {
			s.sendSelection(p, []byte(packet))
		}
		return true
	}
	n.ConsumeFever = func(number int, now, amount int32) bool {
		_, v := s.battlePlayer(h, b.Entry(number))
		if v == nil {
			return false
		}
		_, err := v.timers.Consume(&v.login.State, now, amount)
		return err == nil
	}
	n.RidingExpired = func(number int) bool {
		_, v := s.battlePlayer(h, b.Entry(number))
		return v != nil && v.walk.remaining < 1
	}
	n.RidingTurn = func(number int) bool {
		_, v := s.battlePlayer(h, b.Entry(number))
		if v == nil || !v.walk.riding {
			return false
		}
		v.walk.remaining = max(0, v.walk.remaining-50)
		return true
	}
	n.SkillFever = func(number int, now int32) bool {
		p, v := s.battlePlayer(h, b.Entry(number))
		if v == nil {
			return false
		}
		previous := v.timers.Fever
		active := v.timers.Active(&v.login.State, now, false)
		if previous != 0 && !active {
			s.sendSelection(p, []byte(Numbers("MTg", v.login.State.FeverHaveTime, 0)))
		}
		return active
	}
	n.SkillMessage = func(number int, id int32, total, experience int32) {
		p, v := s.battlePlayer(h, b.Entry(number))
		if v == nil {
			return
		}
		msg := s.cfg.messages[id]
		if id == 724 {
			if s.cfg.setup.Numbers["battledebugmsg"] == 0 {
				return
			}
			name := v.login.State.Name
			msg = fmt.Sprintf(msg, name[:min(32, len(name))], total, experience)
		}
		if msg != "" {
			s.sendSelection(p, []byte(textPacket("Zd", msg)))
		}
	}
	n.SkillUpdated = func(number, slot int, level, riding bool) bool {
		p, v := s.battlePlayer(h, b.Entry(number))
		if v == nil {
			return false
		}
		return s.battleSkillUpdated(p, v, slot, level, riding)
	}
}

func (s *server) battleSkillUpdated(p *link, v *player, slot int, level, riding bool) bool {
	l, d := &v.login, s.cfg.data
	summary, err := skillRange(l, d.Skills, slot, slot+1)
	if err != nil {
		return false
	}
	out := ""
	if !riding {
		out = summary
	}
	if level {
		capacity := max(1, min(30, int(s.cfg.primary.Integer("maxtechlevel", 11))))
		if riding {
			if l.Recalculate(d, s.cfg.primary) != nil {
				return false
			}
			out += maskedNumbers("aPc", 0x200000, l.Status.Modifiers[2]) + maskedNumbers("UU", 0x800, l.State.DuelPoint)
		}
		send := func(i int) bool {
			tech, err := techSelection(l, d, capacity, p.login.kind, s.cfg.messages, -1, i)
			if err != nil {
				return false
			}
			out += tech
			return true
		}
		for i := 0; i < min(len(l.Skills), int(l.State.HaveSkillLimit)); i++ {
			if riding && i != slot {
				continue
			}
			previous := l.Skills[i].Techs
			l.RefreshTechs(i, d.Skills, capacity)
			if !riding && !slices.Equal(previous, l.Skills[i].Techs) && !send(i) {
				return false
			}
		}
		if !send(slot) {
			return false
		}
	}
	if riding {
		out += summary
	}
	s.sendSelection(p, []byte(out))
	return true
}
