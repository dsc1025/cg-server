package app

import (
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
	"time"
)

type techArea struct {
	indices []int
	best    int
}

func (v *player) updateArea(d *resource.Data, point resource.Point) bool {
	if !v.area.Update(d, v.login.State.WhichType, point.Location, point.X, point.Y) {
		return false
	}
	if v.regionPoint != point {
		v.techAreas = nil
	}
	v.regionPoint = point
	return true
}
func (v *player) techArea(d *resource.Data, skill int32) techArea {
	if a, ok := v.techAreas[skill]; ok {
		return a
	}
	if v.techAreas == nil {
		v.techAreas = make(map[int32]techArea)
	}
	ids, best := d.Auxiliary.Matches(v.regionPoint, skill)
	result := techArea{ids, best}
	v.techAreas[skill] = result
	return result
}
func (v *player) effectPackets(d *resource.Data, loc resource.Location, at time.Time) string {
	v.effectMask = 0
	var b strings.Builder
	b.WriteString(mapEffect(0, 0))
	for _, e := range d.Effects {
		if e.Location != loc || !e.Matches(at) {
			continue
		}
		var on int32
		if e.Enabled {
			on = 1
			v.effectMask |= e.Mask
		} else {
			v.effectMask &^= e.Mask
		}
		b.WriteString(mapEffect(int32(e.Mask), on))
	}
	return b.String()
}
func (s *server) refreshEffects(at time.Time) {
	if s.draining || s.saves == nil || s.cfg.data == nil || s.lastEffectSecond == at.Unix() {
		return
	}
	s.lastEffectSecond = at.Unix()
	type effectUpdate struct {
		mask   uint32
		packet []byte
	}
	cache := make(map[resource.Location]effectUpdate)
	for _, slot := range s.slots {
		p := s.links[slot]
		v := s.observer(p)
		if v == nil {
			continue
		}
		loc := v.regionPoint.Location
		u, ok := cache[loc]
		if !ok {
			u.mask = s.cfg.data.Mask(loc, at)
			cache[loc] = u
		}
		if u.mask == v.effectMask {
			continue
		}
		if u.packet == nil {
			u.packet = []byte(v.effectPackets(s.cfg.data, loc, at))
			cache[loc] = u
		}
		s.sendSelection(p, u.packet)
		v.effectMask = u.mask
	}
}
