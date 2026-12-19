package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
)

func (v *player) parameterPacket(event int32, values ...int32) string {
	a := &v.login.State
	record := fmt.Sprintf("%s|%d|%d|%d|%d", protocol.Number(int32(v.presence.Object.Number())), a.X, a.Y, event, a.Dir)
	for _, value := range values {
		record += fmt.Sprintf("|%d", value)
	}
	return textPacket("NI", record)
}

func (v *player) injuryNotice() string {
	var injury int32
	if v.login.State.Injury != 0 {
		injury = 1
	} else if v.walk.riding {
		if pet := v.login.Pets[int(v.login.State.DefaultPet)]; pet != nil && pet.Fields[38] != 0 {
			injury = 1
		}
	}
	return v.parameterPacket(45, injury)
}

func (s *server) receiveParameter(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry {
		return handled, nil
	}
	n := func(i int) int32 { return protocol.Integer(protocol.Field(q.fields, i)) }
	s.verifyWalk(p, v, n(1), n(2))
	action := n(3)
	if q.fields[0] == "klF" {
		v.parameter = action
		out := v.parameterPacket(46, action)
		s.nearbyPacket(p.recipient, p, out)
		return handled, []byte(out)
	}
	if action == 70 {
		return handled, []byte(s.dismount(p, v))
	}
	if action == 62 && !v.walk.battle {
		l := &v.login
		image, effects := l.State.BaseImageNumber, l.Effects
		if l.Recalculate(s.cfg.data, s.cfg.primary) != nil {
			return failed, nil
		}
		if image != l.State.BaseImageNumber || effects != l.Effects {
			out := v.parameterPacket(60, l.State.BaseImageNumber, max(0, l.Effects[0]), 0)
			s.nearbyPacket(p.recipient, p, out)
			return handled, []byte(out)
		}
	}
	if action < 2 || action > 39 {
		return handled, nil
	}
	if (action == 7 || action >= 11 && action <= 19) && s.cfg.data.Appearance.Allowed(v.login.State.BaseBaseImageNumber) {
		action = 31
	}
	v.action = action
	if action <= 19 || action == 30 || action == 31 {
		s.watchGround(p, v, int(action))
		s.nearbyPacket(p.recipient, p, v.parameterPacket(action))
	}
	return handled, nil
}

func (s *server) receiveSkill(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry || v.walk.battle {
		return handled, nil
	}
	n := func(i int) int { return int(protocol.Integer(protocol.Field(q.fields, i))) }
	result, out, _ := s.executeSkill(q, p, v, n(1), n(2), n(3))
	return result, out
}

func (s *server) executeSkill(q request, p *link, v *player, slot, index, target int) (outcome, []byte, bool) {
	alternate := slot >= 200
	if alternate {
		slot %= 200
	} else if slot > 99 {
		slot %= 100
	}
	l, d := &v.login, s.cfg.data.Skills
	if d == nil || slot < 0 || slot >= len(l.Skills) || index < 0 || index >= len(l.Skills[slot].Techs) {
		return handled, nil, false
	}
	i, ok := d.TechIndex[l.Skills[slot].Techs[index]]
	if !ok {
		return handled, nil, false
	}
	tech := &d.Techs[i]
	if d.Limit(tech.Fields[2], l.State.MainJob) < tech.Fields[3] {
		return handled, nil, false
	}
	if tech.Text[1] == "TECH_Rider" {
		if v.walk.riding {
			return handled, []byte(s.dismount(p, v)), true
		}
		out := s.mount(p, v, tech, int32(q.now.Unix()))
		return handled, []byte(out), v.walk.riding
	}
	result, out := s.workSkill(q, p, v, slot, index, target, tech, alternate)
	return result, out, result == handled && len(out) > 0
}

func ridePetPacket(slot int, pet *character.Pet) string {
	f, a := &pet.Fields, &pet.Status.Values
	return maskedNumbers("IsSy "+protocol.Number(int32(slot)), 0x7c78, f[9], a[0], f[10], a[1], a[2], a[3], a[4], a[5], a[6])
}

func (s *server) mount(p *link, v *player, tech *resource.Tech, now int32) string {
	l := &v.login
	cost := l.SkillCost(tech, s.cfg.data.Skills)
	if l.State.ForcePoint < cost {
		return ""
	}
	slot := int(l.State.DefaultPet)
	pet := l.Pets[slot]
	steps, ok := l.RidingSteps(pet, tech, s.cfg.data, s.itemRoll)
	if !ok {
		return textPacket("Zd", "")
	}
	return s.startRiding(p, v, tech.Fields[3], steps, cost, now)
}

func (s *server) startRiding(p *link, v *player, grade, steps, cost, now int32) string {
	l := &v.login
	slot := int(l.State.DefaultPet)
	pet := l.Pets[slot]
	var out, notice string
	var shown int32
	if v.displaySlot >= 0 {
		if other := l.Pets[v.displaySlot]; other != nil {
			other.Fields[70] &^= 16
			out += maskedNumbers("IsSy "+protocol.Number(int32(v.displaySlot)), 0x1000000, other.Fields[70])
		}
		v.displaySlot = -1
		shown = steps
		if rec, err := s.playerRecord(v); err == nil {
			notice = textPacket("nsY", rec)
		}
	}
	w := &v.walk
	w.riding, w.remaining, w.cost, w.extraCost = true, steps, 0, v.timers.Fever > now
	w.speed = s.cfg.data.Growth.Speed(pet.Fields[2], grade)
	l.State.ForcePoint -= cost
	notice += v.parameterPacket(70, pet.Fields[1], shown, -1)
	s.nearbyPacket(p.recipient, p, notice)
	out += notice + maskedNumbers("UU", 0x40000, w.speed) + ridePetPacket(slot, pet)
	return out + maskedNumbers("aPc", 0x400008, l.State.ForcePoint, l.Status.Modifiers[1])
}

func (s *server) dismount(p *link, v *player) string {
	w := &v.walk
	if !w.riding {
		return ""
	}
	w.riding, w.speed, w.extraCost = false, 100, false
	l := &v.login
	slot := int(l.State.DefaultPet)
	notice := v.parameterPacket(70, -1, -1, -1) + v.injuryNotice()
	s.nearbyPacket(p.recipient, p, notice)
	out := notice + maskedNumbers("UU", 0x40000, 100)
	if pet := l.Pets[slot]; pet != nil {
		out += ridePetPacket(slot, pet)
	}
	for i, skill := range l.Skills {
		if skill.ID != 1009 {
			continue
		}
		gain, ok := l.AddSkillExperience(i, w.cost/5, s.cfg.data.Skills)
		if !ok || !gain.Changed {
			break
		}
		if gain.LevelChanged {
			if l.Recalculate(s.cfg.data, s.cfg.primary) != nil {
				p.entry.Closing = true
				break
			}
			capacity := max(1, min(30, int(s.cfg.primary.Integer("maxtechlevel", 11))))
			l.RefreshTechs(i, s.cfg.data.Skills, capacity)
			tech, err := techPackets(l, s.cfg.data, capacity, p.login.kind, s.cfg.messages, skill.ID)
			if err == nil {
				out += tech
			}
		}
		packet, err := skillRange(l, s.cfg.data.Skills, i, i+1)
		if err == nil {
			out += packet
		}
		break
	}
	return out
}
