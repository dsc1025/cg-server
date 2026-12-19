package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"slices"
)

func (v *player) validTrade() bool {
	for i, slot := range v.trade.offer.Items {
		if !v.login.TradeItem(slot) || v.login.Items[slot] != v.trade.items[i] || *v.login.Items[slot] != v.trade.values[i] {
			return false
		}
	}
	for i, slot := range v.trade.offer.Pets {
		pet := v.login.Pets[slot]
		if pet == nil || pet.Fields[56] != 0 || snapshotOfferedPet(pet) != v.trade.pets[i] {
			return false
		}
	}
	return true
}

func (s *server) commitTrade(p *link, v *player, q *link, t *player, now int32) (outcome, []byte) {
	players := [2]*player{v, t}
	links := [2]*link{p, q}
	var sides [2]character.TradeSide
	var packets, notices [2]string
	var battle [2]int
	for i, owner := range players {
		sides[i] = character.TradeSide{Login: &owner.login, Page: owner.inventoryPage, Offer: owner.trade.offer, Eat: owner.petEat, Display: owner.displaySlot}
		battle[i] = int(owner.login.State.DefaultPet)
	}
	ok := s.world.EditPair(v.presence, &v.login, t.presence, &t.login, func(a, b *character.Login) bool {
		if !v.validTrade() || !t.validTrade() || !character.ExchangeTrade(&sides[0], &sides[1], max(1, s.cfg.primary.Integer("maxgoldhave", 1))) {
			return false
		}
		for i, side := range sides {
			owner := players[i]
			if side.Login.Recalculate(s.cfg.data, s.cfg.primary) != nil {
				return false
			}
			view := inventoryView{s.cfg, side.Login, now}
			for _, item := range players[1-i].trade.items {
				if item.Fields[63] == 0 || item.Fields[16] == 0 {
					packets[i] += periodicStatus(side.Login)
					break
				}
			}
			packets[i] += view.slots(side.Page, side.Items...)
			if slices.Contains(side.Offer.Pets, battle[i]) {
				packets[i] += maskedNumbers("IsSy "+protocol.Number(int32(battle[i])), 0x1000000, 0)
			}
			if side.Display != owner.displaySlot {
				copyPlayer := *owner
				copyPlayer.displaySlot = side.Display
				record, err := s.playerRecord(&copyPlayer)
				if err != nil {
					return false
				}
				notices[i] = textPacket("nsY", record) + copyPlayer.injuryPacket()
				packets[i] += notices[i]
			}
			for _, slot := range side.Pets {
				out, err := s.petSlotPackets(view, slot, false)
				if err != nil {
					return false
				}
				packets[i] += out
			}
			if sides[0].Offer.Gold != 0 || sides[1].Offer.Gold != 0 {
				packets[i] += maskedNumbers("aPc", 0x8000000, side.Login.State.Gold)
			}
			packets[i] += textPacket("Zd", s.cfg.messages[1386]) + Numbers("We", 2)
			preview := links[i].stream
			if _, err := preview.Encode([]byte(packets[i]), s.dict, false); err != nil {
				return false
			}
		}
		return true
	})
	v.trade, t.trade = tradeState{}, tradeState{}
	if !ok {
		var out string
		for i, side := range sides {
			if pet := side.LevelRejected; pet != nil {
				name := pet.Text[1]
				if name == "" {
					name = pet.Text[0]
				}
				out = textPacket("Zd", fmt.Sprintf(s.cfg.messages[1389], players[1-i].login.State.Name, name))
				break
			}
		}
		out += textPacket("Zd", s.cfg.messages[1387]) + textPacket("Zd", s.cfg.messages[1385]) + Numbers("We", 0)
		s.sendSelection(q, []byte(out))
		return handled, []byte(out)
	}
	for i, owner := range players {
		side := sides[i]
		owner.displaySlot, owner.petEat = side.Display, side.Eat
		for _, slot := range side.Offer.Pets {
			s.recallPet(owner, slot)
			if slot == battle[i] {
				packets[i] += s.dismount(links[i], owner)
			}
		}
		if notices[i] != "" {
			s.nearbyPacket(links[i].recipient, links[i], notices[i])
		}
	}
	s.sendSelection(q, []byte(packets[1]))
	return handled, []byte(packets[0])
}
