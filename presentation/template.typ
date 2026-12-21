#let section-state = state("section", none)
#let section-list-state = state("section list", ())

#let section-counter = counter("section")
#let slide-counter = counter("slide")


#let palette = (
  red: rgb("#F44336"),
  purple: rgb("#9C27B0"),
  blue: rgb("#2196F3"),
  cyan: rgb("#00BCD4"),
  green: rgb("#4CAF50"),
  amber: rgb("#FFC107"),
  orange: rgb("#FF9800")
)

#let lerp(t, lo, hi) = lo + t * (hi - lo)
#let inv-lerp(x, lo, hi) = (x - lo) / (hi - lo)

#let header-fill = gradient.linear(palette.cyan, palette.blue, palette.purple)
// #let header-fill = gradient.linear(palette.red, palette.orange, palette.amber)

#let SECTION_BULLET_OUTER_RADIUS = 0.6em
#let SECTION_BULLET_INNER_RADIUS = 0.4em

#let slide(
  show-section: true,
  show-section-list: true,
  show-counter: true,

  step-counter: true,

  body
) = {

  if step-counter {
    slide-counter.step()
  }
  

  context page(
    flipped: true,
    margin: 0pt,

  {
    let current-section = section-state.get()

    // Header
    place(top, block(
      fill: header-fill,
      width: 100%,
      height: 8%,
      {
        if show-section {
          place(left + horizon, dx: 1em, text(fill: white, weight: "bold", current-section.body))
        }
      }
    ))

    // Footer
    place(bottom, block(
      fill: header-fill,
      width: 100%,
      height: 8%,
      {
        if show-counter {
          place(right + horizon, dx: -1em, text(fill: white, weight: "bold", slide-counter.display("1 / 1", both: true)))
        }

        
        if show-section-list {
          let x = 2em
          for (i, section) in section-list-state.final().enumerate() {

            // let outer-radius = 0.8em - (section.level - 1) * 0.3em
            let outer-radius = 0.8em * calc.pow(0.75, section.level - 1)
            let inner-radius = outer-radius - 0.2em

            if section == current-section {
              place(horizon + left, dx: x + outer-radius - inner-radius, circle(fill: white, stroke: none, radius: inner-radius))
            }

            place(horizon + left, dx: x, link(section.location, circle(stroke: white + 2pt, radius: outer-radius)))
            x += 2 * outer-radius + 0.5em

          }
        }
      }
    ))

    place(horizon + left, block(inset: 2em, width: 100%, body))
  })
}



#let section(body, level: 1) = context {

  let s = (
    body: body,
    location: here(),
    level: level
  )

  section-state.update(s)
  section-list-state.update(it => it + (s,))
  section-counter.step(level: level)
}


#let section-slide(body, level: 1) =  context {
  let s = (
    body: body,
    location: here(),
    level: level
  )

  section-state.update(s)
  section-list-state.update(it => it + (s,))
  section-counter.step(level: level)

  context slide(
    step-counter: false,
    show-counter: false,
  {
    let sections = section-list-state.final()
    
    let current-counter = section-counter.get()

    let max-section-level = section-list-state.final().map(section => section.level).fold(0, (x, y) => calc.max(x, y))

    // #sections.filter(section => section.level == s.level)

    // Search the index of the first and last sections in the same category (same level, no higher level in between)

    let index-this = sections.position(section => section-counter.at(section.location) == current-counter)

    // [section : #s \ ]
    // [section counter : #section-counter.get() \ ]
    // line(length: 100%)

    if index-this == none {
      [ERROR ?]
    } else {
      let parent = sections.find(section => section-counter.at(section.location) == current-counter.slice(0, level - 1))
      
      let siblings = sections.filter(section => section.level == level and section-counter.at(section.location).slice(0, level - 1) == current-counter.slice(0, level - 1))

      if parent != none {
        let h
        if max-section-level == 2 {
          h = 0.
        } else {
          inv-lerp(level, 2, max-section-level)
        }
        text(size: 2em, weight: "bold", fill: header-fill.sample(h * 100%), parent.body)
      }

      for sibling in siblings {
        block(link(sibling.location, text(size: 1.5em, weight: "bold", fill: if sibling == s {black} else {luma(50%)}, sibling.body)))
      }


    }
  })
}