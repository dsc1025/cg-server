package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
)

func (s *server) petReactions(p *link, v *player, event int) {
	if s.itemRoll == nil {
		return
	}
	c := cell(p)
	seen := make(map[game.Handle[game.Object]]bool)
	for dx := int32(-11); dx <= 11; dx++ {
		for dy := int32(-11); dy <= 11; dy++ {
			at := game.Cell{Map: c.Map, Floor: c.Floor, X: c.X + dx, Y: c.Y + dy}
			for _, h := range s.world.Objects.At(at) {
				view := s.world.Objects.Appearance(h)
				pet := view.Pet
				if pet == nil || view.Hidden || seen[h] {
					continue
				}
				seen[h] = true
				f := &pet.Fields
				action := event
				switch {
				case f[56] == 2 || f[56] == 4:
					if event != 5 || at != frontCell(p, v) {
						continue
					}
					action = s.itemRoll(8, 9)
				case f[56] != 0:
					continue
				case pet.Loyalty < 100:
					if c.Map != 3 && s.itemRoll(0, 30) == 1 {
						s.stepPet(h, s.itemRoll(0, 7), 100)
					}
					continue
				default:
					dir := v.login.State.Dir & 7
					d := offsets[dir]
					if uint(event) >= 32 || uint32(0xc0000769)&(1<<event) == 0 || pet.Text[3] != v.login.State.CDKey || f[7]&7 != (dir+4)&7 ||
						(dx != d[0] || dy != d[1]) && (dx != 2*d[0] || dy != 2*d[1]) {
						continue
					}
				}
				source := p.recipient
				source.X, source.Y = at.X, at.Y
				packet := fmt.Sprintf("%s|%d|%d|%d|%d", protocol.Number(int32(h.Number())), at.X, at.Y, action, f[7])
				s.nearbyPacket(source, nil, textPacket("NI", packet))
			}
		}
	}
}
