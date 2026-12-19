package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
)

type mapRegion struct {
	bounds [6]int32
	layers [3][]uint16
}

func (s *server) region(bounds [6]int32) (mapRegion, error) {
	return s.readRegion(bounds, false)
}
func (s *server) readRegion(bounds [6]int32, project bool) (mapRegion, error) {
	group, floor, x, y, right, bottom := bounds[0], bounds[1], bounds[2], bounds[3], bounds[4], bounds[5]
	m := s.cfg.data.FindMap(resource.Location{Group: int(group), Floor: uint32(floor)})
	if m == nil || right < x || bottom < y || int64(right)-int64(x) > 45 || int64(bottom)-int64(y) > 45 {
		return mapRegion{}, protocol.ErrFrame
	}
	size := m.Width * m.Height
	if size <= 0 || len(m.Tiles) != size || len(m.Objects) != size || m.Extension != nil && len(m.Collision) != size {
		return mapRegion{}, protocol.ErrFrame
	}
	r := mapRegion{bounds: [6]int32{group, floor}}
	if int(x) >= m.Width || int(y) >= m.Height || right <= 0 || bottom <= 0 {
		return r, nil
	}
	x, y = max(0, x), max(0, y)
	right, bottom = min(right, int32(m.Width)), min(bottom, int32(m.Height))
	r.bounds = [6]int32{group, floor, x, y, right, bottom}
	pendingEvent := uint16(0)
	for row := y; row < bottom; row++ {
		for col := x; col < right; col++ {
			idx := int(row)*m.Width + int(col)
			raw := pendingEvent
			pendingEvent = 0
			if m.Extension != nil {
				raw |= m.Collision[idx]
			}
			if group == 3 && m.Tiles[idx] == 0x735 {
				if project {
					pendingEvent = 10
					break
				}
				raw |= 10
			} else if _, ok := s.cfg.data.Warps[point(game.Cell{Map: group, Floor: floor, X: col, Y: row})]; ok {
				raw |= 10
			} else {
				for _, h := range s.world.Objects.At(game.Cell{Map: group, Floor: floor, X: col, Y: row}) {
					obj, ok := s.world.Objects.Get(h)
					if !ok {
						continue
					}
					var event int32
					if obj.Fields[0] == 4 {
						event = 10
					} else if a := s.world.Objects.Appearance(h); a.NPC != nil && uint32(a.NPC.WhichType-1) > 2 {
						event = a.Event
					}
					if event != 0 {
						if event < 0 || event > 65535 {
							return mapRegion{}, protocol.ErrFrame
						}
						if project {
							raw = uint16(event)
							if m.Extension != nil {
								raw |= m.Collision[idx]
							}
						} else {
							raw |= uint16(event)
						}
						break
					}
				}
			}
			r.layers[0] = append(r.layers[0], m.Tiles[idx])
			r.layers[1] = append(r.layers[1], m.Objects[idx])
			if !project {
				raw = m.Information(int(col), int(row), raw)
			}
			r.layers[2] = append(r.layers[2], raw)
		}
	}
	if pendingEvent != 0 {
		r.layers[2] = append(r.layers[2], pendingEvent)
	}
	return r, nil
}
func (r *mapRegion) packet() string {
	var b strings.Builder
	b.WriteString(strings.TrimSuffix(Numbers("aBS", r.bounds[:]...), "\n"))
	if len(r.layers[0]) > 0 {
		for layer, v := range r.layers {
			if layer != 0 {
				b.WriteByte('|')
			}
			for i, n := range v {
				if i != 0 {
					b.WriteByte(',')
				}
				if layer == 0 || n != 0 {
					b.WriteString(protocol.Number(int32(n)))
				}
			}
		}
	}
	b.WriteString(" \n")
	return b.String()
}
