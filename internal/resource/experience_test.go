package resource

import "testing"

func TestExperience(t *testing.T) {
	d := Data{files: map[string][]byte{"explistfile": []byte("10\n20"), "partyexplistfile": []byte("8\n7\t6"), "battlerebirthfile": []byte("bad\n")}}
	p := d.progression(Sources{Enabled: func(string) bool { return false }, RebirthLevels: 6})
	for level, want := range map[int]int32{0: 10, 1: 20, 2: 0x79d7747f, 4: -1} {
		if n, ok := p.Experience(false, level, 3); !ok || n != want {
			t.Fatal(level, n)
		}
	}
	if n, _ := p.Experience(true, 2, 800); n != 16 {
		t.Fatal(n)
	}
	if v, _ := p.Rate(2, false); v != 6 || p.Battle[0][2] != 150 || p.Battle[5][2] != 600 {
		t.Fatal(v)
	}
	if _, ok := p.Rate(3, true); ok {
		t.Fatal("missing party")
	}
	if v, ok := p.RebirthValue(3, 6, 2, func(a, b int) int { return b }); !ok || v != 396 {
		t.Fatal(v)
	}
	if _, ok := p.RebirthValue(0, 7, 2, nil); ok {
		t.Fatal("overflow")
	}
}
