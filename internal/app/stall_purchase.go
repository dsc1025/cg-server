package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
)

func (s *server) purchaseStall(p *link, b *player, slot int, now int32) string {
	reject := Numbers("Yx", 100)
	target := b.browse
	if slot < 0 || slot > 27 || slot >= 5 && slot < 8 || target.id == 0 {
		return reject
	}
	clearTarget := func(code int32) string { b.browse = stallTarget{}; return Numbers("Yx", code) }
	q := s.links[target.seller.Slot]
	a := s.observer(q)
	if a == nil || q.entry.ID != target.seller || a.presence.Object != target.object {
		return clearTarget(1)
	}
	st := a.stall
	if st == nil || a.stallID != target.id || st.position != cell(q) || s.stalls[st.position] != a {
		return clearTarget(2)
	}
	if p == q || !stallAdjacent(p, q) {
		return clearTarget(100)
	}
	if b.stallBusy() {
		return reject
	}
	var dest, index int
	if slot < 5 {
		for dest < 5 && b.login.Pets[dest] != nil {
			dest++
		}
		if dest == 5 {
			return Numbers("Yx", 4)
		}
		index = 20 + slot
	} else {
		dest = freeInventory(&b.login, b.inventoryPage)
		if dest < 0 {
			return Numbers("Yx", 3)
		}
		index = slot - 8
	}
	price := st.prices[index]
	if price < 1 {
		return Numbers("Yx", 6)
	}
	if b.login.State.Gold < price {
		return Numbers("Yx", 5)
	}
	message := func(id int32, args ...any) string {
		return textPacket("Zd", shortField(fmt.Sprintf(s.cfg.messages[id], args...), 63))
	}
	if int64(a.login.State.Gold)+int64(price) > int64(s.goldLimit()) {
		s.sendSelection(q, []byte(message(1885, price)))
		return Numbers("Yx", 7) + message(1884, price)
	}
	var name, receipt, notice, appearance string
	var failure int32
	battle := a.login.State.DefaultPet == int32(slot)
	if slot < 5 {
		pet := st.pets[slot]
		if pet == nil || a.login.Pets[slot] != pet || pet.Fields[56] != 0 {
			return clearTarget(10)
		}
		name = pet.Text[0]
		if int64(pet.Fields[8])-int64(b.login.State.Level) > 5 {
			return reject + message(1886, name)
		}
		failure = 12
	} else {
		item := st.items[index]
		if item == nil || slot >= len(a.login.Items) || a.login.Items[slot] != item {
			return clearTarget(8)
		}
		name = item.Text[1]
		if def := s.template(item.Fields[0]); def != nil {
			name = def.Text[1]
		}
		failure = 9
	}
	ok := s.world.EditPair(a.presence, &a.login, b.presence, &b.login, func(from, to *character.Login) bool {
		seller := inventoryView{s.cfg, from, now}
		buyer := inventoryView{s.cfg, to, now}
		if slot >= 8 {
			item := from.Items[slot]
			from.Items[slot], to.Items[dest] = nil, item
			notice = seller.slots(a.inventoryPage, slot)
			if item.Fields[63] != 0 && item.Fields[16] != 0 {
				if from.Recalculate(s.cfg.data, s.cfg.primary) != nil {
					return false
				}
				notice += periodicStatus(from)
			}
			receipt = buyer.slots(b.inventoryPage, dest)
		} else {
			pet := from.Pets[slot]
			if to.Pets == nil {
				return false
			}
			delete(from.Pets, slot)
			to.Pets[dest] = pet
			pet.Fields[70] = 0
			if pet.Text[2] != "" {
				pet.Text[2] = to.State.CDKey
			}
			if to.RecalculatePet(dest, s.cfg.data, s.cfg.primary) != nil {
				return false
			}
			if battle {
				from.State.DefaultPet = -1
				notice = maskedNumbers("IsSy "+protocol.Number(int32(slot)), 0x1000000, 0)
			}
			if a.displaySlot == slot {
				copyPlayer := *a
				copyPlayer.displaySlot = -1
				record, err := s.playerRecord(&copyPlayer)
				if err != nil {
					return false
				}
				appearance = textPacket("nsY", record)
				notice += appearance
			}
			removed, err := s.petSlotPackets(seller, slot, false)
			if err != nil {
				return false
			}
			notice += removed
			receipt, err = s.petSlotPackets(buyer, dest, false)
			if err != nil {
				return false
			}
		}
		from.State.Gold += price
		to.State.Gold -= price
		notice += maskedNumbers("aPc", 0x8000000, from.State.Gold) + message(1889, name, price)
		receipt += maskedNumbers("aPc", 0x8000000, to.State.Gold) + message(1888, name, price) + Numbers("Yx", 0)
		for _, side := range []struct {
			peer *link
			out  string
		}{{q, notice}, {p, receipt}} {
			preview := side.peer.stream
			if _, err := preview.Encode([]byte(side.out), s.dict, false); err != nil {
				return false
			}
		}
		return true
	})
	if !ok {
		if slot < 5 {
			return clearTarget(failure) + message(1887, name)
		}
		return clearTarget(failure)
	}
	if slot < 5 {
		st.pets[slot] = nil
		s.recallPet(a, slot)
		notice = s.dismount(q, a) + notice
		b.petEat[dest], a.petEat[slot] = a.petEat[slot], 0
		if a.displaySlot == slot {
			a.displaySlot = -1
			s.nearbyPacket(q.recipient, q, appearance)
		}
	} else {
		st.items[index] = nil
	}
	s.sendSelection(q, []byte(notice))
	return receipt
}
