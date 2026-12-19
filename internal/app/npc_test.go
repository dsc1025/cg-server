package app

import (
	"errors"
	"github.com/dsc1025/cg-server/internal/resource"
	"maps"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func checkNPCSources(t *testing.T, d *resource.Data) {
	files, err := os.ReadDir(resource.NPCEventDirectory)
	if err != nil {
		t.Fatal(err)
	}
	mapHeaders := 0
	for _, f := range files {
		if f.Type().IsRegular() {
			if _, err := resource.ReadNPCEvent(f.Name()); err != nil {
				b, readErr := os.ReadFile(filepath.Join(resource.NPCEventDirectory, f.Name()))
				if readErr == nil && len(b) >= 6 && string(b[:6]) == "LS2MAP" {
					t.Log("LS2MAP header", f.Name(), len(b))
					mapHeaders++
					continue
				}
				t.Error(err)
			}
		}
	}
	missing, empty, found, skipped := 0, 0, 0, 0
	for i, n := range d.NPCs[:d.BaseNPCCount] {
		if n.TypeName() != "Event" {
			continue
		}
		_, err := n.EventSource()
		switch {
		case err == nil:
			found++
		case n.Argument == "" && errors.Is(err, os.ErrInvalid):
			t.Log("record", i+1, err)
			empty++
		case errors.Is(err, os.ErrNotExist):
			t.Log("record", i+1, err)
			missing++
		default:
			t.Error(err)
		}
	}
	for i, r := range d.Rooms {
		if d.FindMap(resource.Location{Group: 0, Floor: uint32(r[2])}) == nil {
			t.Log("room record", i+1, "id", r[0], "missing floor", r[2])
			skipped++
			continue
		}
		if r[15] <= 0 || r[16] < r[15] {
			t.Fatal("room range", i+1, r)
		}
		for floor := r[15]; floor <= r[16]; floor++ {
			m := d.FindMap(resource.Location{Group: 3, Floor: uint32(floor)})
			if m == nil || m.HouseRoom != r[0] {
				t.Fatal("room copy", i+1, floor)
			}
		}
	}
	t.Log("sources", len(files), mapHeaders, found, empty, missing, len(d.Rooms), skipped)
	if mapHeaders != 6 || found != 3894 || empty != 322 || missing != 10 || len(d.Rooms) != 40 || skipped != 0 {
		t.Fatal("NPC source baseline")
	}
}

func TestNPCEventPaths(t *testing.T) {
	for _, name := range []string{"", ".", "..", "x..y", "a/b", "a\\b", "a:b", "a|b", strings.Repeat("x", 1015)} {
		if _, err := resource.ReadNPCEvent(name); !errors.Is(err, os.ErrInvalid) {
			t.Fatal(name, err)
		}
	}
}

func checkNPCDefinitions(t *testing.T, d *resource.Data) {
	t.Helper()
	types := map[string]int{}
	locations := map[resource.Location]int{}
	multi := map[string]int{}
	fixed := map[string]int{}
	total := 0
	for i, n := range d.NPCs[:d.BaseNPCCount] {
		name, at := n.TypeName(), n.Position()
		if name == "" || name == "DUMY" || name == "Quiz" {
			t.Fatal(i, name)
		}
		types[name]++
		locations[at.Location]++
		if n.Fields[7] != n.Fields[9] || n.Fields[8] != n.Fields[10] {
			multi[name]++
			if n.FixedKind() != 0 {
				t.Fatal("multi-cell spawn", i)
			}
		}
		if n.FixedKind() != 0 {
			fixed[name]++
			total++
		}
	}
	t.Log("definitions", d.BaseNPCCount, "types", len(types), "maps", len(locations), "fixed", total, fixed, "multi", multi)
	if d.BaseNPCCount != 10164 || len(types) != 52 || len(locations) != 1610 || len(fixed) != 9 || total+multi["Event"] != 4944 ||
		!maps.Equal(multi, map[string]int{"Event": 95, "TownPeople": 15, "Dengon": 1}) {
		t.Fatal("NPC definition baseline")
	}
	if locations[resource.Location{Group: 0, Floor: 11015}] != 11 {
		t.Fatal("灵堂 NPC definitions")
	}
}
