package resource

import "testing"

func TestEncounterArea(t *testing.T) {
	loc := Location{0, 2}
	m := &Map{Width: 3, Height: 2}
	d := Data{Maps: Maps{loc: m}, Encounters: []Encounter{{3: 2, 6: 1, 7: 1, 11: 10}, {3: 2, 4: 1, 5: 1, 8: -1, 9: 130, 11: 1}, {3: 2, 6: 1, 7: 1, 11: 1}}}
	for range 2 {
		if i, ok := d.EncounterAt(loc, 1, 1); !ok || i != 1 {
			t.Fatal(i)
		}
		a := EncounterArea{Transition: 3}
		if !a.Update(&d, 1, loc, 1, 1) || a.Values != [2]int32{0, 100} || a.Transition != 0 {
			t.Fatal(a)
		}
		a.Override8A0, a.Override8A4 = 60, 1
		if !a.Update(&d, 1, loc, 1, 1) || a.Values != [2]int32{60, 60} || a.Previous != 60 {
			t.Fatal(a)
		}
		if a.Update(&d, 1, loc, 3, 1) || a.Previous != 60 || !a.Update(&d, 1, loc, 2, 1) || a.Previous != 0 {
			t.Fatal(a)
		}
		m.bind(d.Encounters, []int{0, 1, 2})
	}
}
func TestEncounterSelection(t *testing.T) {
	e, enc, p := formationFixture()
	enc[0], enc[12], enc[13], enc[24], enc[34] = 611, 612, 100, 0, 55
	e.Groups[0].Fields[1], e.Groups[0].Fields[2] = 5, 6
	e.Groups[0].Names[1] = "3,2"
	d := Data{Enemies: e, Encounters: []Encounter{enc, {0: 612}, {0: 613}}}
	calls := 0
	draw := func(a, b int) int {
		calls++
		if calls == 2 && (a != -1 || b != 0) {
			t.Fatal(a, b)
		}
		return b
	}
	f, ok := d.RollEncounter(0, func(id int32) bool { return id == 5 }, draw, p)
	if !ok || f.Next != 1 || f.Level != 55 || f.Count != 5 || f.Positions[0] != 3 || calls != 9 {
		t.Fatal(f, calls)
	}
	f, ok = d.RollEncounter(0, func(int32) bool { return true }, draw, p)
	if !ok || f.Available || f.Enemies[0] != -1 {
		t.Fatal(f)
	}
	d.Encounters[0][10] = 11
	if _, ok = d.RollEncounter(0, func(int32) bool { return true }, draw, p); ok {
		t.Fatal("count")
	}
	for _, v := range [][3]int{{1, 99, 0}, {1, 100, 2}, {2, 90, 1}, {2, 91, 2}} {
		if i, ok := d.SpecialEncounter(v[0], func(int, int) int { return v[1] }); !ok || i != v[2] {
			t.Fatal(v)
		}
	}
}
