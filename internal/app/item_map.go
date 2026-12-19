package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func (s *server) masterKey(p *link, v *player, view inventoryView, slot int) (outcome, []byte) {
	return s.commitItem(p, v, func(l *character.Login) (string, bool) {
		item := l.Items[slot]
		if item.Fields[70] <= 0 {
			return textPacket("Zd", s.cfg.messages[1023]), true
		}
		dest := freeInventory(l, v.inventoryPage)
		if dest < 0 {
			return textPacket("Zd", s.cfg.messages[1022]), true
		}
		if !item.ArgumentValid() {
			return "", false
		}
		if !s.world.HasItemSpace() {
			return textPacket("Zd", s.cfg.messages[1024]), true
		}
		key := character.NewItem(0x4aaf, view.now, s.cfg.data, s.cfg.primary, s.itemRoll)
		if key == nil {
			return textPacket("Zd", s.cfg.messages[1024]), true
		}
		key.Text[3] = item.Text[3]
		l.Items[dest] = key
		item.Fields[70]--
		return view.slots(v.inventoryPage, dest) + textPacket("Zd", s.cfg.messages[1025]), true
	})
}

func mapDirection(dx, dy int32) int32 {
	angles := [...]float32{
		0.0, 0.895174, 1.789911, 2.683775, 3.576334,
		4.467159, 5.355825, 6.241914, 7.125016, 8.004729,
		8.880659, 9.752425, 10.619655, 11.481991, 12.339087,
		13.190611, 14.036243, 14.875682, 15.708638, 16.534838,
		17.354025, 18.165957, 18.970408, 19.767169, 20.556045,
		21.336859, 22.109448, 22.873665, 23.629378, 24.376469,
		25.114835, 25.844388, 26.565051, 27.276763, 27.979474,
		28.673147, 29.357754, 30.03328, 30.699723, 31.357085,
		32.005383, 32.64464, 33.274888, 33.896167, 34.508523,
		35.112011, 35.706691, 36.29263, 36.869898, 37.438572,
		37.998732, 38.550465, 39.093859, 39.629005, 40.156,
		40.67494, 41.185925, 41.689059, 42.184443, 42.672185,
		43.15239, 43.625165, 44.09062, 44.548862, 45.0,
	}
	x, y := float32(dx), float32(dy)
	if x < 0 {
		x = -x
	}
	if y < 0 {
		y = -y
	}
	fraction := min(x, y) / max(x, y) * 64
	lower := int(fraction)
	fraction -= float32(lower)
	angle := angles[lower]*(1-fraction) + angles[min(lower+1, 64)]*fraction
	switch {
	case y > x && dx < 0 && dy < 0:
		angle = 270 - angle
	case y > x && dy < 0:
		angle += 270
	case y > x && dx < 0:
		angle += 90
	case y > x:
		angle = 90 - angle
	case dx < 0 && dy < 0:
		angle += 180
	case dy < 0:
		angle = 360 - angle
	case dx < 0:
		angle = 180 - angle
	}
	angle += 180
	if angle >= 360 {
		angle -= 360
	}
	for i := range 8 {
		if angle < 22.5+45*float32(i) {
			return 1006 + int32((i+7)%8)
		}
	}
	return 1013
}

func mapHint(a *character.State, t resource.Point) int32 {
	switch {
	case a.MapID == 1 || a.MapID == 0 && (a.Floor == 100 || a.Floor == 300 || a.Floor == 400):
		return 1020
	case a.MapID == 0 && a.Floor == 777:
		return 1018
	case int(a.MapID) != t.Group:
		return 1015
	case uint32(a.Floor) != t.Floor:
		return 1005
	}
	x, y := int32(t.X)-a.X, int32(t.Y)-a.Y
	if x*x+y*y < 10000 {
		return 1014
	}
	return mapDirection(x, y)
}

func (s *server) useMap(p *link, v *player, view inventoryView, slot int) (outcome, []byte) {
	return s.commitItem(p, v, func(l *character.Login) (string, bool) {
		item := l.Items[slot]
		f := &item.Fields
		number := s.cfg.setup.Numbers["servernumber"]
		cached := f[70] != 0 || f[71] != 0
		if cached && f[73] != number {
			return textPacket("Zd", s.cfg.messages[1016]), true
		}
		var choices []resource.DungeonEntrance
		for _, t := range s.cfg.data.DungeonEntrances() {
			if cached {
				if t.Sequence == f[70] && t.Config == f[71] {
					choices = append(choices, t)
					break
				}
			} else if t.Floor == 100 || t.Floor == 200 || t.Floor == 400 {
				choices = append(choices, t)
			}
		}
		if len(choices) == 0 {
			if !cached || s.cfg.data.Dungeons != nil && s.cfg.data.Dungeons.Contains(resource.DungeonKey{Config: f[71], Sequence: f[70]}) {
				return textPacket("Zd", s.cfg.messages[1017]), true
			}
			l.Items[slot] = nil
			return textPacket("Zd", s.cfg.messages[1002]) + textPacket("Zd", fmt.Sprintf(s.cfg.messages[1350], item.Text[1])) + view.slots(v.inventoryPage, slot), true
		}
		t := choices[0]
		if !cached {
			if s.itemRoll == nil {
				return "", false
			}
			selected := s.itemRoll(0, len(choices)-1)
			if selected < 0 || selected >= len(choices) {
				return "", false
			}
			t = choices[selected]
			f[70], f[71], f[72], f[73] = t.Sequence, t.Config, t.Index, number
		}
		id := mapHint(&l.State, t.Point)
		message := s.cfg.messages[id]
		if id == 1014 {
			message = fmt.Sprintf(message, t.X, t.Y)
		}
		return textPacket("Zd", message), true
	})
}
