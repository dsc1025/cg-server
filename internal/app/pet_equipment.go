package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
)

func (s *server) receivePetEquipment(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry {
		return handled, nil
	}
	pos := func(index int) character.EquipmentSlot {
		owner := int(protocol.Integer(protocol.Field(q.fields, index)))
		slot := int(protocol.Integer(protocol.Field(q.fields, index+1)))
		if owner == 0 && slot >= 8 {
			slot += v.inventoryPage * 20
		}
		return character.EquipmentSlot{Owner: owner, Slot: slot}
	}
	from, to := pos(1), pos(3)
	var out string
	var message int32
	ok := s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		var changes []character.EquipmentSlot
		changes, message = l.MovePetEquipment(from, to, v.inventoryPage, s.cfg.data, s.cfg.primary)
		if len(changes) == 0 {
			return false
		}
		view := inventoryView{s.cfg, l, int32(q.now.Unix())}
		for _, change := range changes {
			if change.Owner == 0 {
				out += view.slots(v.inventoryPage, change.Slot)
				continue
			}
			slot := change.Owner - 1
			record, err := view.petRecord(l.Pets[slot], change.Slot)
			if err != nil {
				return false
			}
			out += textPacket("iKe "+protocol.Number(int32(slot)), record)
		}
		for _, owner := range [...]int{from.Owner, to.Owner} {
			if owner == 0 {
				continue
			}
			status, err := petStatus(l, owner-1, s.cfg.data, max(1, int(s.cfg.primary.Integer("maxlevel", 130))))
			if err != nil {
				return false
			}
			out += status
		}
		preview := p.stream
		_, err := preview.Encode([]byte(out), s.dict, false)
		return err == nil
	})
	if !ok {
		if message != 0 {
			return handled, []byte(textPacket("Zd", s.cfg.messages[message]))
		}
		return handled, nil
	}
	return handled, []byte(out)
}
