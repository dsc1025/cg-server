package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/storage"
	"strconv"
	"strings"
)

func (s *server) bankEvent(p *link, command string) (outcome, []byte) {
	if command != "portalbank" {
		return unmatched, nil
	}
	v := s.observer(p)
	if v == nil {
		return handled, nil
	}
	return s.openBank(p, v.bankPage)
}

func (s *server) openBank(p *link, page int) (outcome, []byte) {
	v := s.observer(p)
	if v == nil || v.walk.battle {
		return handled, nil
	}
	pages := min(int(v.login.State.MaxPoolItemHaveLimit)/20, int(v.login.State.MaxPoolPetHaveLimit)/5)
	if pages < 1 {
		return handled, nil
	}
	page = min(pages-1, max(0, page))
	for i := page * 5; i < page*5+5; i++ {
		if v.login.BankPetStatus(i, s.cfg.data, s.cfg.primary) != nil {
			return failed, nil
		}
	}
	v.bankPage = page
	packet := s.bankPagePacket(v, p.login.kind == 1)
	if !p.entry.OpenWindow(int32(v.presence.Object.Number()), 339, 2, 0) {
		return failed, nil
	}
	return handled, []byte(packet)
}

func (s *server) receiveBankPage(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry {
		return handled, nil
	}
	page := max(1, protocol.Integer(protocol.Field(q.fields, 1)))
	return s.openBank(p, int(page-1))
}

func bankArgs(text string, batch bool) (byte, [6]int32, bool) {
	var args [6]int32
	if text == "" || text[0] == '|' {
		return 0, args, false
	}
	op, start, count := text[0], 1, 0
	if batch {
		op, start, count = 'A', 0, 6
	} else {
		switch op {
		case 'G', 'D':
			count = 1
		case 'P':
			count = 2
		case 'I':
			count = 3
		default:
			return 0, args, false
		}
	}
	fields := strings.SplitN(text, "|", start+count+1)
	for i := range count {
		if i+start >= len(fields) || fields[i+start] == "" {
			if op == 'I' && i == 2 {
				args[i] = -1
				continue
			}
			return 0, args, false
		}
		n, err := strconv.ParseInt(fields[i+start], 10, 32)
		if err != nil {
			return 0, args, false
		}
		args[i] = int32(n)
	}
	return op, args, !batch || args != [6]int32{}
}

func (s *server) receiveBankWindow(q request) (outcome, []byte) {
	n := func(i int) int32 { return protocol.Integer(protocol.Field(q.fields, i)) }
	if n(3) != 339 {
		return unmatched, nil
	}
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry || v.walk.battle || n(4) != int32(v.presence.Object.Number()) || n(5) != 0 {
		return handled, nil
	}
	s.verifyWalk(p, v, n(1), n(2))
	if q.entry.Closing {
		return handled, nil
	}
	op, args, ok := bankArgs(protocol.Unescape(protocol.Field(q.fields, 6)), p.login.kind == 1)
	if !ok {
		return handled, nil
	}
	view := inventoryView{s.cfg, &v.login, int32(q.now.Unix())}
	resolve := func(raw int32) character.BankSlot {
		i := int(raw)
		if i >= 100 {
			width := 20
			if op == 'P' {
				width = 5
			}
			return character.BankSlot{Bank: true, Slot: i - 100 + width*v.bankPage}
		}
		if op == 'I' && i >= 0 {
			i += v.inventoryPage * 20
		}
		return character.BankSlot{Slot: i}
	}
	from, to := resolve(args[0]), resolve(args[1])
	if op == 'I' || op == 'A' {
		s.expireInventory(p, v, view.now)
	}
	var status outcome
	var reply []byte
	switch {
	case op == 'I' && !from.Bank && !to.Bank:
		status, reply = s.moveInventory(p, v, view, from.Slot, to.Slot, args[2], false)
	case op == 'P' && !from.Bank && !to.Bank:
		q.fields = []string{"Ukuy", protocol.Number(args[0]), protocol.Number(args[1])}
		status, reply = s.receivePetSwap(q)
	default:
		status, reply = s.bankTransfer(p, v, view, op, args, from, to)
	}
	if status == handled && len(reply) > 0 && !q.entry.OpenWindow(n(4), 339, 2, 0) {
		return failed, nil
	}
	return status, reply
}

func (s *server) bankTransfer(p *link, v *player, view inventoryView, op byte, args [6]int32, from, to character.BankSlot) (outcome, []byte) {
	carried := max(1, s.cfg.primary.Integer("maxgoldhave", 1))
	bank := max(1, s.cfg.primary.Integer("maxpoolgoldhave", 100))
	object := int32(v.presence.Object.Number())
	deadlines := v.petEat
	defaultPet := int(v.login.State.DefaultPet)
	var previous [5]*character.Pet
	for i := range previous {
		previous[i] = v.login.Pets[i]
	}
	var out string
	ok := s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		var changes character.BankChanges
		switch op {
		case 'I':
			if !l.BankItem(from, to, args[2]) {
				return false
			}
			changes.Items = []character.BankSlot{from, to}
		case 'P':
			if !l.BankPet(from, to) {
				return false
			}
			changes.Pets = []character.BankSlot{from, to}
		case 'G', 'D':
			if !l.State.BankGold(op == 'G', args[0], carried, bank) {
				return false
			}
		case 'A':
			var valid bool
			changes, valid = l.BankBatch(args, v.inventoryPage, carried, bank)
			if !valid {
				return false
			}
		default:
			return false
		}
		for slot, old := range previous {
			if old == l.Pets[slot] {
				continue
			}
			if v.walk.riding && defaultPet == slot {
				return false
			}
			deadlines[slot] = bankPetDeadline(old, l.Pets[slot], deadlines[slot], uint32(view.now))
		}
		if (len(changes.Items) != 0 || len(changes.Pets) != 0) && l.Recalculate(s.cfg.data, s.cfg.primary) != nil {
			return false
		}
		if op != 'A' {
			out = maskedNumbers("aPc", 0x8000000, l.State.Gold)
		}
		var records strings.Builder
		for _, pos := range changes.Items {
			if !pos.Bank {
				out += view.slots(v.inventoryPage, pos.Slot)
			} else {
				decimalFields(&records, int32(pos.Slot%20))
				records.WriteString(bankItemRecord(l.Bank[pos.Slot]))
			}
		}
		for _, pos := range changes.Pets {
			if pos.Bank {
				if l.BankPetStatus(pos.Slot, s.cfg.data, s.cfg.primary) != nil {
					return false
				}
				decimalFields(&records, int32(pos.Slot%5))
				records.WriteString(bankPetRecord(l.BankPets[pos.Slot], s.cfg.data.Skills, false, false))
			} else {
				packet, err := s.petSlotPackets(view, pos.Slot, true)
				if err != nil {
					return false
				}
				out += packet
			}
		}
		switch op {
		case 'A':
			for _, gold := range changes.Gold {
				out += maskedNumbers("aPc", 0x8000000, gold)
			}
			out += s.bankPagePacket(v, true)
		case 'G', 'D':
			out += bankPacket(object, "G|"+strconv.Itoa(int(l.State.PoolGold)))
		default:
			out += bankPacket(object, string(op)+"|"+strings.TrimSuffix(records.String(), "|"))
		}
		preview := p.stream
		_, err := preview.Encode([]byte(out), s.dict, false)
		return err == nil
	})
	if !ok {
		return handled, nil
	}
	v.petEat = deadlines
	for i, old := range previous {
		if old == v.login.Pets[i] {
			continue
		}
		out += s.clearPetDisplay(p, v, i)
	}
	return handled, []byte(out)
}

func bankPetDeadline(old, next *character.Pet, deadline int32, now uint32) int32 {
	if old != nil {
		old.Fields[46] = storage.EatRemaining(deadline, now)
	}
	if next != nil {
		return storage.EatDeadline(next.Fields[46], now)
	}
	return 0
}

func (s *server) clearPetDisplay(p *link, v *player, i int) string {
	h := v.presence.FieldPets[i]
	if h != (game.Handle[game.Object]{}) {
		s.fieldPetNotice(h, true)
		s.world.Objects.Remove(h)
		v.presence.FieldPets[i] = game.Handle[game.Object]{}
	}
	if v.displaySlot == i {
		v.displaySlot = -1
		if record, err := s.playerRecord(v); err == nil {
			notice := textPacket("nsY", record)
			s.nearbyPacket(p.recipient, p, notice)
			return notice
		}
	}
	return ""
}
