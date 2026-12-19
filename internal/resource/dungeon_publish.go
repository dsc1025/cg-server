package resource

import (
	"fmt"
	"strconv"
	"strings"
)

func dungeonColumns(fields []int32) string {
	var line strings.Builder
	for _, v := range fields {
		line.WriteString(strconv.FormatInt(int64(v), 10))
		line.WriteByte('\t')
	}
	return line.String()
}

func dungeonWarpNPC(k DungeonKey, from, to Point, image, flag int32) NPC {
	n := NPC{Argument: fmt.Sprintf("%d|%d|%d|%d|15|0|0|0|0|0|0|0|0|%d|", to.Group, to.Floor, to.X, to.Y, flag)}
	n.Fields = [22]int32{1, k.Config, k.Sequence, 1, 1, int32(from.Group), int32(from.Floor), 18: image, 20: 1}
	for i := 7; i <= 14; i += 2 {
		n.Fields[i], n.Fields[i+1] = int32(from.X), int32(from.Y)
	}
	return n
}

func (d *Data) addDungeonNPCs(npcs []NPC) {
	for i := d.BaseNPCCount; i < len(d.NPCs) && len(npcs) > 0; i++ {
		if d.NPCs[i].Type < 0 {
			d.NPCs[i] = npcs[0]
			npcs = npcs[1:]
		}
	}
	d.NPCs = append(d.NPCs, npcs...)
}

// Validate the whole batch before changing any live lookup. Encounter indices
// are assigned here because another instance can expire during generation.
func (w *DungeonWorkers) publish(d *Data, b *DungeonBuild, floors []GeneratedFloor, now int32) bool {
	if d.Dungeons != b.active || w.Queue.current[b.job.worker] != b.job || len(floors) != len(b.reservations) || b.sourceIndex >= len(d.Encounters) || d.Encounters[b.sourceIndex] != b.source {
		return false
	}
	for loc, m := range b.outside {
		if m == nil || d.FindMap(loc) != m {
			return false
		}
	}
	for k := range d.Dungeons.active {
		if k.Sequence == b.key.Sequence {
			return false
		}
	}
	staged := Maps{}
	for i, f := range floors {
		r, m := b.reservations[i], f.Map
		loc := Location{1, r.ID}
		if !w.Slots.owns(r) || r.published || d.Maps[loc] != nil || m == nil || m.ID != r.ID || m.Sequence != b.key.Sequence || m.DungeonID != b.key.Config {
			return false
		}
		staged[loc] = m
	}
	valid := func(p Point) bool {
		m := staged[p.Location]
		if m == nil {
			m = d.FindMap(p.Location)
		}
		return m != nil && p.X >= 0 && p.Y >= 0 && p.X < m.Width && p.Y < m.Height
	}
	var rows DungeonRows
	var npcs []NPC
	warps := map[Point]Point{}
	add := func(from, to Point, image, flag int32) bool {
		if _, ok := d.Warps[from]; ok {
			return false
		}
		if _, ok := warps[from]; ok {
			return false
		}
		warps[from] = to
		n := dungeonWarpNPC(b.key, from, to, image, flag)
		npcs = append(npcs, n)
		return true
	}
	indices := make([]int, len(floors))
	records := make([]Encounter, len(floors))
	cursor := 0
	for i, f := range floors {
		npcs = append(npcs, f.npcs...)
		for _, link := range f.Warps {
			if !valid(link.From) || !valid(link.To) || !add(link.From, link.To, link.SourceImage, link.SourceFlag) || link.BothWays && !add(link.To, link.From, link.DestinationImage, link.DestinationFlag) {
				return false
			}
		}
		if f.conditionItem != 0 {
			loc := Location{1, f.Map.ID}
			from, to := Point{loc, 10, 15}, Point{loc, 12, 7}
			if !valid(from) || !valid(to) || !add(from, to, 0x19263, 0) || !add(to, from, 0x19263, 0) {
				return false
			}
			npcs[len(npcs)-2].Argument = fmt.Sprintf("1|%d|12|7|15|%d|1|1|0|0|0|0|0|0|", loc.Floor, f.conditionItem)
		}
		for cursor < len(d.Encounters) && d.Encounters[cursor][2] != -1 {
			cursor++
		}
		if cursor >= 65535 {
			return false
		}
		indices[i] = cursor
		cursor++
		m, e := f.Map, b.source
		e[0], e[1], e[2], e[3] = b.key.Config, b.key.Sequence, 1, int32(m.ID)
		e[4], e[5], e[6], e[7] = 0, 0, int32(m.Width), int32(m.Height)
		e[34], e[35] = f.EncounterBase, f.EncounterStep
		records[i] = e
		rows.Encounters = append(rows.Encounters, dungeonColumns(e[:]))
		for j := range m.Encounters {
			m.Encounters[j] = uint16(indices[i])
		}
	}
	for _, n := range npcs {
		rows.NPC = append(rows.NPC, n.dungeonRow())
	}
	if !d.Dungeons.Register(b.key, rows, &b.config, b.exit, b.name, now, false) {
		return false
	}
	for i, f := range floors {
		if indices[i] == len(d.Encounters) {
			d.Encounters = append(d.Encounters, records[i])
		} else {
			d.Encounters[indices[i]] = records[i]
		}
		w.Slots.Publish(d, b.reservations[i], f.Map)
	}
	if d.Warps == nil {
		d.Warps = map[Point]Point{}
	}
	for from, to := range warps {
		d.Warps[from] = to
	}
	d.addDungeonNPCs(npcs)
	return true
}
