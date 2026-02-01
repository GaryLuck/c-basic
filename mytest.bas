5 dim a(11)
10 let c = 1
20 print c
25 let a(c) = c * 2
27 print "loc", c
28 print "val", a(c)
30 let c = c+1
40 if c <= 10 then goto 20
50 let c =  1
60 print c
62 print "loc",c
65 print "val", a(c)
70 let c = c + 1
80 if c <= 10 then goto 60
90 end
