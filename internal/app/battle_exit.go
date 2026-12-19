package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
)

func (s *server) clearCombat(id session.ID, v *player, b *game.BattleRuntime) {
	v.restoreDuel(max(b.Created, b.Now))
	if b.Type == 2 {
		v.login.State.DataFlags1 &^= 16
	}
	v.walk.battle = false
	v.battle = battleHandle{}
	v.battleReturn = b.Type
	if p := s.links[id.Slot]; p != nil && p.recipient.ID == id {
		p.recipient.Battle = -1
	}
}

func (s *server) exitCombatant(h battleHandle, b *game.BattleRuntime, e *game.BattleEntry, v *player, logout, force bool) bool {
	id, n := e.Actor.Session, e.Actor.Number
	if !e.Exiting {
		if !force {
			s.exitEquipment(h, b, e)
		}
		b.BeginExit(e, s.cfg.data, logout)
	}
	if !force && b.ExitStatus(e) {
		l := &v.login
		if l.Recalculate(s.cfg.data, s.cfg.primary) != nil {
			return false
		}
		for i := 0; i < 5; i++ {
			if l.Pets[i] != nil && l.RecalculatePet(i, s.cfg.data, s.cfg.primary) != nil {
				return false
			}
		}
		v.restoreDuel(max(b.Created, b.Now))
		if p, _ := s.battlePlayer(h, e); !logout && p != nil && !p.entry.Closing {
			if v.walk.riding && v.walk.remaining < 1 {
				s.sendSelection(p, []byte(s.dismount(p, v)))
			}
			for i, skill := range l.Skills {
				if skill.ID == 1009 {
					s.battleSkillUpdated(p, v, i, false, false)
				}
			}
			s.notifyExit(p, v, b)
		}
	}
	if !b.DetachPlayer(n) {
		return false
	}
	s.clearCombat(id, v, b)
	return true
}

func (s *server) notifyExit(p *link, v *player, b *game.BattleRuntime) {
	l := &v.login
	a, r := &l.State, &l.Status
	fields := []int32{a.HP, r.Values[0], a.ForcePoint, r.Values[1]}
	for _, n := range r.Attributes {
		fields = append(fields, n/100)
	}
	fields = append(fields, a.Exp)
	fields = append(fields, r.Values[2:6]...)
	fields = append(fields, r.Modifiers[2], r.Modifiers[1])
	for _, n := range r.Elements {
		fields = append(fields, max(0, n))
	}
	out := maskedNumbers("aPc", 0x7ef23fe, fields...) + maskedNumbers("UU", 0x5800, a.DuelPoint, a.Injury, a.Penalty)
	var slots []int
	for i, item := range l.Items[:min(8, len(l.Items))] {
		if item != nil {
			slots = append(slots, i)
		}
	}
	if len(slots) > 0 {
		out += (inventoryView{s.cfg, l, max(b.Created, b.Now)}).slots(v.inventoryPage, slots...)
	}
	for i := 0; i < 5; i++ {
		pet := l.Pets[i]
		if pet == nil {
			continue
		}
		f, u := &pet.Fields, &pet.Status
		if v.walk.riding && int(a.DefaultPet) == i && v.battlePetLevels[i] == pet {
			if status, err := petStatus(l, i, s.cfg.data, max(1, int(s.cfg.primary.Integer("maxlevel", 130)))); err == nil {
				out += status
			}
			continue
		}
		values := []int32{f[9], u.Values[0], f[10], u.Values[1], f[41]}
		values = append(values, u.Values[2:6]...)
		values = append(values, pet.Loyalty)
		for _, n := range u.Elements {
			values = append(values, max(0, n))
		}
		values = append(values, f[70], f[38])
		out += maskedNumbers("IsSy "+protocol.Number(int32(i)), 0x30fbcf8, values...)
	}
	if b.Type == 2 {
		f := a.DataFlags1
		out += Numbers("SkBD", int32((f&8)>>3|(f&96)>>2))
	}
	s.sendSelection(p, []byte(out+Numbers("QBt", a.X, a.Y, a.Dir)))
}

func (s *server) reclaimBattle(h battleHandle, b *game.BattleRuntime) {
	if b.Type != 3 {
		s.world.EachBattle(func(k battleHandle, w *game.BattleRuntime) error {
			if w.Type == 3 && w.Observed == h {
				s.reclaimBattle(k, w)
			}
			return nil
		})
	}
	for id, v := range s.saves.players {
		if v.battle != h {
			continue
		}
		if v.presence != nil {
			e := b.Entry(v.presence.Actor.Number())
			if e != nil && e.Actor.Session == id && e.Actor.Player == &v.login && s.exitCombatant(h, b, e, v, false, true) {
				continue
			}
		}
		s.clearCombat(id, v, b)
	}
	s.world.ReleaseBattle(h)
}
