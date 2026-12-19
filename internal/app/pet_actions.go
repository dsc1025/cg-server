package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"strings"
)

func (s *server) petStatePackets(l *character.Login, slot int, bank bool) (string, error) {
	d := s.cfg.data
	n := protocol.Number(int32(slot))
	pet := l.Pets[slot]
	if pet == nil {
		return textPacket("IsSy "+n, "0") + textPacket("AU "+n, "0"), nil
	}
	status, err := petStatus(l, slot, d, max(1, int(s.cfg.primary.Integer("maxlevel", 130))))
	if err != nil {
		return "", err
	}
	skills, err := petSkills(l, slot, d, s.itemRoll)
	if err != nil {
		return "", err
	}
	points := Numbers("sA", int32(slot), pet.Fields[42])
	out := status + skills + points
	if bank {
		out = status + points + skills
	}
	return out, nil
}

func (s *server) petSlotPackets(view inventoryView, slot int, bank bool) (string, error) {
	out, err := s.petStatePackets(view.login, slot, bank)
	pet := view.login.Pets[slot]
	if err != nil || pet == nil {
		return out, err
	}
	n := protocol.Number(int32(slot))
	for i := range pet.Equipment {
		record, err := view.petRecord(pet, i)
		if err != nil {
			return "", err
		}
		out += textPacket("iKe "+n, record)
	}
	return out, nil
}

func (s *server) receivePetSwap(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry || v.walk.battle {
		return handled, nil
	}
	from := int(protocol.Integer(protocol.Field(q.fields, 1)))
	to := int(protocol.Integer(protocol.Field(q.fields, 2)))
	if from < 0 || from >= 5 || to < 0 || to >= 5 || v.login.Pets[from] == nil {
		return handled, nil
	}
	var out string
	ok := s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		if !l.SwapPets(from, to) {
			return false
		}
		view := inventoryView{s.cfg, l, int32(q.now.Unix())}
		for _, slot := range [...]int{from, to} {
			packet, err := s.petSlotPackets(view, slot, false)
			if err != nil {
				return false
			}
			out += packet
		}
		preview := p.stream
		_, err := preview.Encode([]byte(out), s.dict, false)
		return err == nil
	})
	if !ok {
		return failed, nil
	}
	v.petEat[from], v.petEat[to] = v.petEat[to], v.petEat[from]
	h := &v.presence.FieldPets
	h[from], h[to] = h[to], h[from]
	switch v.displaySlot {
	case from:
		v.displaySlot = to
	case to:
		v.displaySlot = from
	}
	return handled, []byte(out)
}

func (s *server) nearbyPacket(source game.Recipient, except *link, packet string) {
	s.viewers(source, false, func(other *link, _ *player) {
		if other != except {
			s.sendSelection(other, []byte(packet))
		}
	})
}

func (s *server) receivePetName(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	slot := int(protocol.Integer(protocol.Field(q.fields, 1)))
	if v == nil || p.entry != q.entry || slot < 0 || slot >= 5 || v.login.Pets[slot] == nil {
		return handled, nil
	}
	pet := v.login.Pets[slot]
	if pet.Fields[56] != 0 {
		return handled, nil
	}
	key := v.login.State.CDKey
	if pet.Fields[0] != 3 || len(key) >= 32 {
		return failed, nil
	}
	if pet.Text[2] != "" && pet.Text[2] != key {
		return handled, []byte(textPacket("Zd", s.cfg.messages[784]))
	}
	name := protocol.Unescape(protocol.Field(q.fields, 2))
	old := pet.Text
	if name == "" || name == pet.Text[0] {
		pet.Text[1], pet.Text[2] = "", ""
	} else {
		first, _, _ := strings.Cut(name, "|")
		pet.Text[1], pet.Text[2] = loginText(first, 31), key
	}
	out := textPacket("IsSy "+protocol.Number(int32(slot)), protocol.Number(0x800000)+"|"+pet.Text[1]+"|")
	if v.displaySlot == slot {
		r, err := s.playerRecord(v)
		if err != nil {
			pet.Text = old
			return failed, nil
		}
		notice := textPacket("nsY", r)
		s.nearbyPacket(p.recipient, p, notice)
		out += notice
	}
	if pet.Fields[70] == 3 {
		s.fieldPetNotice(v.presence.FieldPets[slot], false)
	}
	return handled, []byte(out)
}
