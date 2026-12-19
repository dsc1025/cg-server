package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
)

func revealTicket(item *character.Item, kind int, messages map[int32]string) (string, bool) {
	n := int(item.Fields[71])
	symbols := item.Text[3]
	if n < 0 || n >= 6 || n >= len(symbols) || symbols[n] < 1 || symbols[n] > 6 {
		return "", false
	}
	id := [...]int32{974, 987, 994}[kind] + int32(symbols[n]) - 1
	prefix := []rune(item.Text[2])
	text := string(prefix[:min(n, len(prefix))]) + messages[id]
	item.Fields[71]++
	if n == 5 && item.Fields[70] != 6 {
		return text, true
	}
	item.Text[2] = shortField(text, 31)
	pairs := 0
	for i := 0; i <= n; i++ {
		for j := i + 1; j <= n; j++ {
			if symbols[i] == symbols[j] {
				pairs++
			}
		}
	}
	switch {
	case n == 5:
		item.Text[0] = shortField(messages[983], 31)
	case pairs == 1:
		item.Text[0] = shortField(messages[984], 31)
	case pairs > 1:
		item.Text[0] = shortField(messages[985], 31)
	}
	return text, true
}

func (s *server) useLottery(p *link, v *player, view inventoryView, slot, kind int) (outcome, []byte) {
	return s.commitItem(p, v, func(l *character.Login) (string, bool) {
		options := s.cfg.runtime.Rules.Lottery
		fast := [...]bool{options.GoldFast, options.PetFast, options.ItemFast}[kind]
		notice, ok := s.drawLottery(l, slot, kind, view.now, fast)
		if !ok {
			return "", false
		}
		return view.slots(v.inventoryPage, slot) + notice, true
	})
}

func (s *server) drawLottery(l *character.Login, slot, kind int, now int32, fast bool) (string, bool) {
	item := l.Items[slot]
	prize := item.Fields[70]
	if uint32(prize) > 6 || uint32(item.Fields[71]) > 6 || kind == 1 && prize != 6 && (prize >= 4 || s.itemRoll == nil) {
		return "", false
	}
	if item.Fields[71] == 6 {
		l.Items[slot] = nil
		return "", true
	}
	var notice string
	for {
		text, ok := revealTicket(item, kind, s.cfg.messages)
		if !ok {
			return "", false
		}
		if item.Fields[71] == 6 && prize != 6 {
			id := int32(0x4c79) + prize
			switch kind {
			case 1:
				choice := s.itemRoll(0, 3)
				if choice < 0 || choice > 3 {
					return "", false
				}
				id = 0x4c7f + prize*4 + int32(choice)
			case 2:
				id = 0x4c8f + prize
			}
			reward := character.NewItem(id, now, s.cfg.data, s.cfg.primary, s.itemRoll)
			if reward != nil {
				reward.Text[2] = shortField(text, 31)
				reward.Text[0] = shortField(fmt.Sprintf(s.cfg.messages[981], prize+1), 31)
			}
			l.Items[slot] = reward
			notice = itemNotice(fmt.Sprintf(s.cfg.messages[982], prize+1))
			break
		}
		if !fast || item.Fields[71] == 6 {
			break
		}
	}
	return notice, true
}
