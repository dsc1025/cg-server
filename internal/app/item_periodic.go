package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
)

func periodicSlot(l *character.Login) int {
	for slot := 8; slot < min(28, len(l.Items)); slot++ {
		item := l.Items[slot]
		if item != nil && item.Fields[45] == 22 && item.Fields[47] > 0 {
			return slot
		}
	}
	return -1
}

func periodicStatus(l *character.Login) string {
	a, v := &l.State, &l.Status
	fields := []int32{a.HP, v.Values[0], a.ForcePoint, v.Values[1]}
	fields = append(fields, v.Modifiers[13:16]...)
	fields = append(fields, v.Values[2:]...)
	fields = append(fields, v.Modifiers[2], v.Modifiers[1])
	for _, n := range v.Elements {
		fields = append(fields, max(0, n))
	}
	return maskedNumbers("aPc", 0x7ff1c1e, fields...) + characterDetails(l)
}

func (s *server) enablePeriodic(p *link, v *player, slot int) (outcome, []byte) {
	return s.commitItem(p, v, func(l *character.Login) (string, bool) {
		item := l.Items[slot]
		switch {
		case !fieldUsePeriodic.configured(item):
			return "", true
		case item.Fields[47] != 0:
			return textPacket("Zd", s.cfg.messages[1360]), true
		case l.Status.PeriodicActive:
			return textPacket("Zd", s.cfg.messages[1361]), true
		}
		item.Fields[47] = 1
		if l.Recalculate(s.cfg.data, s.cfg.primary) != nil {
			return "", false
		}
		return textPacket("Zd", s.cfg.messages[1362]) + periodicStatus(l), true
	})
}

func (s *server) tickPeriodic(p *link, v *player, now int32) {
	if !v.login.Status.PeriodicActive || now-v.periodicTime <= 60 || len(v.login.Items) < 28 {
		return
	}
	slot := periodicSlot(&v.login)
	if slot < 0 {
		v.periodicTime = now
		v.login.Status.PeriodicActive = false
		return
	}
	var out string
	if s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		view := inventoryView{s.cfg, l, now}
		item := l.Items[slot]
		remaining := item.Fields[46] - 1
		if remaining >= 0 {
			item.Fields[46], item.Fields[58] = remaining, remaining/5+0x1ab404
			out = view.slots(v.inventoryPage, slot)
		} else {
			name := item.Text[0]
			if item.Fields[63] != 0 {
				name = item.Text[1]
			}
			msg := prepared(fmt.Sprintf(s.cfg.messages[1363], name), 255)
			out = "zdr -1 " + protocol.Escape("P|"+msg) + " 4 0 \n"
			item.Fields[47] = -1
			l.Items[slot] = nil
			if l.Recalculate(s.cfg.data, s.cfg.primary) != nil {
				return false
			}
			out += view.slots(v.inventoryPage, slot) + periodicStatus(l)
		}
		preview := p.stream
		_, err := preview.Encode([]byte(out), s.dict, false)
		return err == nil
	}) {
		v.periodicTime = now
		s.sendSelection(p, []byte(out))
	}
}
