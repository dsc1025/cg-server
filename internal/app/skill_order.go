package app

import "github.com/dsc1025/cg-server/internal/protocol"

func (s *server) receiveSkillOrder(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry {
		return handled, nil
	}
	l, d := &v.login, s.cfg.data
	n := func(i int) int { return int(protocol.Integer(protocol.Field(q.fields, i))) }
	if q.fields[0] == "HJQp" {
		slot := n(1)
		pet := l.Pets[slot]
		if slot < 0 || slot >= 5 || pet == nil || pet.Fields[0] != 3 || pet.Fields[56] != 0 {
			return handled, nil
		}
		skills, sequences := pet.Skills, pet.Sequences
		pet.OrderSkill(n(2), n(3))
		out, err := petSkills(l, slot, d, s.itemRoll)
		if err != nil {
			pet.Skills, pet.Sequences = skills, sequences
			return failed, nil
		}
		return handled, []byte(out)
	}
	if len(l.Skills) == 0 {
		return handled, nil
	}
	source := n(1)
	dest, changed := l.OrderSkill(source, n(2))
	out, err := skillRange(l, d.Skills, dest, dest+1)
	if changed {
		var second string
		if err == nil {
			second, err = skillRange(l, d.Skills, source, source+1)
		}
		if err != nil {
			l.OrderSkill(source, dest)
		}
		out += second
	}
	if err != nil {
		return failed, nil
	}
	return handled, []byte(out)
}
