package resource

import (
	"fmt"
	"os"
	"strings"
)

type Encounter [36]int32

func parseEncounter(line string) (Encounter, bool) {
	var e Encounter
	f := strings.Split(line, "\t")
	if len(f) < 14 {
		return e, false
	}
	fill(e[14:34], -1)
	columns(f, e[:])
	if e[10] < 1 || e[10] > 10 {
		return e, false
	}
	if e[8] > e[9] {
		e[8], e[9] = e[9], e[8]
	}
	for i := 14; i < 24; i++ {
		if e[i] == -1 {
			continue
		}
		for j := i + 1; j < 24; j++ {
			if e[i] == e[j] {
				return e, false
			}
		}
	}
	return e, true
}
func (d *Data) loadMaps(group int, key string) error {
	var valid [65536]bool
	for id := range d.tiles {
		valid[id] = id != 65535
	}
	count := 0
	for _, path := range d.directories[key] {
		b, e := os.ReadFile(path)
		if e != nil || len(b) < 6 || string(b[:6]) != "LS2MAP" {
			continue
		}
		m, e := ParseMap(group, b)
		if e != nil {
			d.degraded[path] = e
			continue
		}
		loc := Location{group, m.ID}
		if d.Maps[loc] != nil {
			d.degraded[path] = ErrMap
			continue
		}
		if m.Extension == nil {
			ok := true
			for i, v := range m.Tiles {
				if !valid[v] || !valid[m.Objects[i]] {
					ok = false
					break
				}
			}
			if !ok {
				d.degraded[path] = ErrMap
				continue
			}
		}
		d.Maps[loc] = m
		count++
	}
	if count == 0 {
		return fmt.Errorf("no usable maps in group %d", group)
	}
	return nil
}
func (d *Data) bindEncounters() error {
	byMap := map[Location][]int{}
	for _, line := range d.Dungeons.static.Encounters {
		e, ok := parseEncounter(line)
		if !ok {
			continue
		}
		loc := Location{int(e[2]), uint32(e[3])}
		byMap[loc] = append(byMap[loc], len(d.Encounters))
		d.Encounters = append(d.Encounters, e)
	}
	if len(d.Encounters) > 65535 {
		return ErrMap
	}
	for loc, m := range d.Maps {
		m.bind(d.Encounters, byMap[loc])
	}
	return nil
}
func (m *Map) bind(records []Encounter, ids []int) {
	m.Encounters = make([]uint16, m.Width*m.Height)
	for i := range m.Encounters {
		m.Encounters[i] = 65535
	}
	for _, id := range ids {
		e := records[id]
		x1, x2 := int(e[4]), int(e[6])
		y1, y2 := int(e[5]), int(e[7])
		right, bottom := max(x1, x2), max(y1, y2)
		if m.Extension == nil {
			right++
			bottom++
		}
		for y := max(0, min(y1, y2)); y < min(bottom, m.Height); y++ {
			for x := max(0, min(x1, x2)); x < min(right, m.Width); x++ {
				i := y*m.Width + x
				prev := int(m.Encounters[i])
				if prev != 0 && prev < len(records) && e[11] <= records[prev][11] {
					continue
				}
				m.Encounters[i] = uint16(id)
				m.EncounterLevel = e[34] + e[35]
			}
		}
	}
}
func (d *Data) FindMap(loc Location) *Map {
	if loc.Group < 0 || loc.Group >= 6 || int32(loc.Floor) < 0 {
		return nil
	}
	m := d.Maps[loc]
	if m != nil && loc.Group == 1 && (d.Dungeons == nil || !d.Dungeons.Contains(DungeonKey{m.DungeonID, m.Sequence})) {
		return nil
	}
	return m
}
