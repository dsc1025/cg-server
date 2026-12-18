package resource

import "testing"

func TestAppearance(t *testing.T) {
	d := Data{files: map[string][]byte{"morphpuk2file": []byte("5\t0\t0\n5\t0\t1"), "morphfile": []byte("7\t3\t9\n8\t5\t11"), "headcoverlistfile": []byte("1\t10\n1\t11\n2\t12\n3\t13")}}
	a := d.appearance()
	if a.Allowed(5) || !a.Allowed(101999) || a.image(650127) != 114195 || a.image(607700) != 114170 {
		t.Fatal("defaults")
	}
	if n, ok := a.Morph.Choose(3, nil); !ok || n != 9 {
		t.Fatal(n)
	}
	d.files["headgear"] = []byte("back: [11]\nfront: [11]")
	a = d.appearance()
	ids := [8]int32{1, 2, 3}
	on := [8]bool{true, true, true}
	if a.Gear[11] != 2 || a.Effects(2, ids, on) != [3]int32{12, 13, 11} || a.Effects(1, ids, on)[0] != 13 || a.image(650127) != 0 {
		t.Fatal(a)
	}
}
