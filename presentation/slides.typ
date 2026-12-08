#import "template.typ": slide, section

#set text(size: 18pt, font: "Ubuntu")



#for i in range(5) {
  section[Section #(i + 1)]

  slide[
    = Hello world
    #lorem(50)
  ]

  slide[
    = Hello world
    #lorem(50)
  ]
}
