#let header-fill = gradient.linear(blue, purple)


#let section-state = state("section", none)
#let section-list-state = state("section list", ())
#let section-counter = counter("section")


#let palette = (
  red: rgb("#F44336"),
  purple: rgb("#9C27B0"),
  blue: rgb("#2196F3"),
  cyan: rgb("#00BCD4"),
  green: rgb("#4CAF50"),
  amber: rgb("#FFC107"),
  orange: rgb("#FF9800")
)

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
    section-counter.step()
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
          place(right + horizon, dx: -1em, text(fill: white, weight: "bold", section-counter.display("1 / 1", both: true)))
        }

        if show-section-list {
          
          for (i, section) in section-list-state.final().enumerate() {
            
            if section == current-section {
              place(horizon + left, dx: 2em + 2em * i - SECTION_BULLET_INNER_RADIUS, circle(fill: white, stroke: none, radius: SECTION_BULLET_INNER_RADIUS))
            }

            place(horizon + left, dx: 2em + 2em * i - SECTION_BULLET_OUTER_RADIUS, link(section.location, circle(stroke: white + 2pt, radius: SECTION_BULLET_OUTER_RADIUS)))

          }
        }
      }
    ))

    place(horizon + left, block(inset: 2em, body))
  })
}



#let section(body) = context {

  let s = (
    body: body,
    location: here()
  )

  section-state.update(s)

  section-list-state.update(it => it + (s,))
}