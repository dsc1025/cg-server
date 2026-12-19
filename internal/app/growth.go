package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"strings"
)

func maskedNumbers(op string, mask int32, values ...int32) string {
	var b strings.Builder
	b.WriteString(protocol.Number(mask))
	b.WriteByte('|')
	decimalFields(&b, values...)
	return textPacket(op, b.String())
}

func (s *server) receiveGrowth(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry || v.walk.battle {
		return handled, nil
	}
	l := &v.login
	var pet *character.Pet
	index := protocol.Integer(protocol.Field(q.fields, 1))
	slot := index
	if q.fields[0] == "kjSK" {
		if uint32(slot) >= 5 || l.Pets[int(slot)] == nil {
			return handled, nil
		}
		pet = l.Pets[int(slot)]
		index = protocol.Integer(protocol.Field(q.fields, 2))
	}
	changed, err := l.AllocatePoint(pet, index, s.cfg.data, s.cfg.primary)
	if err != nil {
		return failed, nil
	}
	var out string
	if pet != nil {
		if changed {
			n := protocol.Number(slot)
			out = maskedNumbers("IsSy "+n, 0x7c50, pet.Status.Values[:]...)
			out += maskedNumbers("AU "+n, 2<<index, pet.Fields[11+index]/100)
		}
		out += Numbers("sA", slot, pet.Fields[42])
	} else {
		if changed {
			a := l.Status.Values
			out = maskedNumbers("aPc", 0x1f0014|0x20<<index, a[0], a[1], l.Status.Attributes[index]/100, a[2], a[3], a[4], a[5], a[6])
		}
		out += Numbers("kg", l.State.LevelUpPoint)
	}
	return handled, []byte(out)
}
