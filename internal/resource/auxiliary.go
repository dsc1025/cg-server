package resource

import (
	"fmt"
	"slices"
	"strings"
	"time"
)

type Point struct {
	Location
	X, Y int
}
type Area struct {
	Name   string
	Fields [33]int32
}
type Effect struct {
	Location
	Mask     uint32
	Enabled  bool
	Schedule [5]string
}
type Auxiliary struct {
	Warps    map[Point]Point
	Areas    []Area
	Effects  []Effect
	Rooms    [][18]int32
	Capacity int
}

func (d *Data) Exit(p Point) (Point, bool) {
	m := d.FindMap(p.Location)
	if m == nil || p.X < 0 || p.X >= m.Width || p.Y < 0 || p.Y >= m.Height {
		return Point{}, false
	}
	v, ok := d.Warps[p]
	if ok && v.Group == 1 && d.FindMap(v.Location) == nil {
		return Point{}, false
	}
	return v, ok
}
func (a *Auxiliary) Matches(p Point, skill int32) ([]int, int) {
	var ids []int
	best := -1
	for i := range a.Areas {
		f := &a.Areas[i].Fields
		if f[1] != skill || int(f[4]) != p.Group || uint32(f[5]) != p.Floor || f[10] < 0 || p.X < int(min(f[6], f[8])) || p.X > int(max(f[6], f[8])) || p.Y < int(min(f[7], f[9])) || p.Y > int(max(f[7], f[9])) {
			continue
		}
		ids = append(ids, i)
		if best < 0 || f[10] < a.Areas[best].Fields[10] {
			best = i
		}
		if len(ids) == 16 {
			break
		}
	}
	return ids, best
}
func (e Effect) Matches(t time.Time) bool {
	s := e.Schedule
	for i, n := range []int{int(t.Month()), t.Day(), t.Hour()} {
		if s[i] == "*" {
			continue
		}
		if !slices.ContainsFunc(strings.Split(s[i], ","), func(v string) bool { return int(decimal(v)) == n }) {
			return false
		}
	}
	if s[3] == "*" || s[4] == "*" {
		return true
	}
	for _, v := range strings.Split(s[3], ",") {
		start := time.Date(t.Year(), t.Month(), t.Day(), t.Hour(), int(decimal(v)), 0, 0, t.Location())
		elapsed := t.Unix() - start.Unix()
		if elapsed > 0 && elapsed < int64(decimal(s[4])) {
			return true
		}
	}
	return false
}
func (a *Auxiliary) Mask(loc Location, t time.Time) uint32 {
	var mask uint32
	for _, e := range a.Effects {
		if e.Location == loc && e.Matches(t) {
			if e.Enabled {
				mask |= e.Mask
			} else {
				mask &^= e.Mask
			}
		}
	}
	return mask
}
func (d *Data) loadAux(s Sources) error {
	d.Warps = map[Point]Point{}
	rows(d.Raw("warpfile"), func(f []string) {
		if len(f) < 7 {
			return
		}
		point := func(i int) Point {
			return Point{Location{0, uint32(decimal(f[i]))}, int(decimal(f[i+1])), int(decimal(f[i+2]))}
		}
		p := point(1)
		if _, ok := d.Warps[p]; !ok {
			d.Warps[p] = point(4)
		}
	})
	d.loadAreas()
	rows(d.Raw("effectfile"), func(f []string) {
		if len(f) < 9 || strings.HasPrefix(f[0], " ") {
			return
		}
		e := Effect{Location: Location{int(decimal(f[0])), uint32(decimal(f[1]))}, Mask: uint32(decimal(f[2])), Enabled: decimal(f[3]) != 0}
		for i := range e.Schedule {
			e.Schedule[i] = clip(f[i+4], 255)
		}
		d.Effects = append(d.Effects, e)
	})
	return d.houses(s, clip(d.Messages[2100], 63))
}

func (d *Data) loadAreas() {
	for _, key := range []string{"techareafile", "tech_areafile"} {
		var a Area
		fill(a.Fields[:], -1)
		rows(d.Raw(key), func(f []string) {
			a.Name = clip(f[0], 63)
			columns(f[1:], a.Fields[:])
			if len(f) < 34 {
				return
			}
			d.Areas = append(d.Areas, a)
			fill(a.Fields[:], -1)
		})
	}
}
func (d *Data) houses(s Sources, name string) error {
	required := 10
	highest := int32(0)
	copies := func(r [18]int32) int {
		if r[1] == 0 {
			return int(s.Slots) + 10
		}
		return 1
	}
	rows(d.Raw("houseroomfile"), func(f []string) {
		var r [18]int32
		columns(f, r[:15])
		highest = max(highest, r[0])
		if r[2] >= 0 {
			required += copies(r)
		}
		d.Rooms = append(d.Rooms, r)
	})
	if highest < 1 || required > 1<<31-1 {
		return ErrMap
	}
	d.Capacity = max(required, s.HouseCapacity)
	byFloor := map[uint32][]int{}
	for i, e := range d.Encounters {
		if e[2] == 3 {
			byFloor[uint32(e[3])] = append(byFloor[uint32(e[3])], i)
		}
	}
	n := uint32(1)
	for i := range d.Rooms {
		r := &d.Rooms[i]
		src := d.FindMap(Location{0, uint32(r[2])})
		if src == nil {
			continue
		}
		x, y := int(r[7]), int(r[8])
		if x < 0 || y < 0 || x >= src.Width || y >= src.Height {
			return fmt.Errorf("room record %d id %d floor %d at (%d,%d): %w", i+1, r[0], r[2], x, y, ErrMap)
		}
		r[15], r[17] = int32(n), -1
		for range copies(*r) {
			m := &Map{ID: n, Name: name, HouseRoom: r[0], SourceFloor: -1, Width: src.Width, Height: src.Height, Tiles: slices.Clone(src.Tiles), Objects: slices.Clone(src.Objects)}
			m.Tiles[y*m.Width+x] = 0x735
			m.bind(d.Encounters, byFloor[n])
			d.Maps[Location{3, n}] = m
			n++
		}
		r[16] = int32(n - 1)
	}
	return nil
}
