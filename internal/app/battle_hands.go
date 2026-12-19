package app

import "github.com/dsc1025/cg-server/internal/character"

type battleHandMove struct {
	from, to, notify int
	emit             bool
}

func planBattleHands(items []*character.Item, page, selection int) battleHandMove {
	var none battleHandMove
	if len(items) < 4 || page < 0 || selection < 0 {
		return none
	}
	main, off := items[2], items[3]
	empty, both := main == nil && off == nil, main != nil && off != nil
	first := 8
	if len(items) >= 9 && page <= (len(items)-9)/20 {
		first += page * 20
	}
	free := -1
	for i := 8; i < len(items); i++ {
		if items[i] == nil {
			if free < 0 {
				free = i
			}
			if i >= first {
				free = i
				break
			}
		}
	}
	emit := battleHandMove{emit: true, notify: -1}
	if selection == 255 {
		if empty {
			return emit
		}
		if free < 0 {
			return none
		}
		from := 2
		switch {
		case main == nil:
			from = 3
		case off == nil:
		case main.Fields[3] == 7:
			from = 3
		case off.Fields[3] != 7:
			return emit
		}
		return battleHandMove{from, free, free, true}
	}
	if selection >= len(items) || page > (len(items)-1-selection)/20 {
		return none
	}
	from := selection + page*20
	item := items[from]
	if item == nil {
		return none
	}
	switch {
	case empty:
		return battleHandMove{from, 2, 2, true}
	case both:
		if item.Fields[5] != 0 && free < 0 {
			return none
		}
		return battleHandMove{from, 2, -1, true}
	case item.Fields[3] <= 6:
		return battleHandMove{from, 2, from, true}
	case item.Fields[3] == 7:
		return battleHandMove{from, 3, from, true}
	default:
		return emit
	}
}

func (s *server) battleHands(p *link, v *player, selection int, now int32) (emit, changed, ok bool) {
	l := &v.login
	count := min(len(l.Items), max(0, int(l.State.ItemLimit)))
	plan := planBattleHands(l.Items[:count], v.inventoryPage, selection)
	if !plan.emit || plan.to == 0 {
		return plan.emit, false, true
	}
	if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool {
		move := l.MoveInventory(plan.from, plan.to, -1, s.cfg.data.Skills, false)
		changed = move.Changed
		return !changed || l.Recalculate(s.cfg.data, s.cfg.primary) == nil
	}) {
		return false, false, false
	}
	if plan.notify >= 0 {
		view := inventoryView{s.cfg, l, now}
		if packet := view.slots(v.inventoryPage, plan.notify); packet != "" {
			s.sendSelection(p, []byte(packet))
		}
	}
	return true, changed, true
}
