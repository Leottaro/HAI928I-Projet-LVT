#import "template.typ": *
// #import "@preview/cetz:0.5.3"

#set text(size: 18pt, font: "Ubuntu")


#section-slide(level: 1)[Simulation]


#let velocity = text(fill: palette.red, $u$)
#let pressure = text(fill: palette.blue, $p$)

#set math.equation(numbering: "(1)")

#slide[
  = Équations de Navier-Stokes

  $
    (partial velocity) / (partial t)
    =
    (-nabla pressure) / rho
    - velocity dot nabla velocity +
    F / rho +
    nu nabla^2 velocity
  $

  $
    "div" velocity = 0
  $
]


#slide[
  = Étapes
  #v(1em)
  #set list(spacing: 1.5em)
  - #[#text(size: 1.2em, [*Advection*]) \ #text(fill: luma(50%))[Faire bouger les différentes quantités dans la grille]]
  - #[#text(size: 1.2em, [*Intégration*]) \ #text(fill: luma(50%))[Gravité, vent, ...]]
  - #[#text(size: 1.2em, [*Projection*]) \ #text(fill: luma(50%))[Retirer la divergence de la vélocité]]
  - #[#text(size: 1.2em, [*Projection*]) \ #text(fill: luma(50%))[Retirer la divergence de la vélocité]]
]



#section-slide(level: 2)[Advection]

#slide[
  = Advection

  #import "@preview/cetz:0.5.3"

  #cetz.canvas({
    import cetz.draw: *

    grid((-2.25, -2.25), (2.25, 2.25), shift: 0.75, stroke: (dash: "dashed"))
    grid((-1.5, -1.5), (1.5, 1.5))

    

    line((1.2, 0.8), (1., 0.), mark: (end: ")>"), stroke: red)
    line((1.2, 0.8), (2., 0.), mark: (end: ")>"), stroke: red)
    line((1.2, 0.8), (1., 1.), mark: (end: ")>"), stroke: red)
    line((1.2, 0.8), (2., 1.), mark: (end: ")>"), stroke: red)

    line((0, 0), (1.2, 0.8), mark: (end: ")>"), stroke: blue)
  })
]


#section-slide(level: 2)[Projection]



/*#slide[
  #let dt = 0.1

  #let fx(x, y) = 0.2 * x + 0.2 * y
  #let fy(x, y) = 0.2 * y

  #let f(x, y) = (fx(x, y), fy(x, y))

  #let dfx_dx(x, y) = (fx(x + dt, y) - fx(x - dt, y)) / (2 * dt)
  #let dfx_dy(x, y) = (fx(x, y + dt) - fx(x, y - dt)) / (2 * dt)
  #let dfy_dx(x, y) = (fy(x + dt, y) - fy(x - dt, y)) / (2 * dt)
  #let dfy_dy(x, y) = (fy(x, y + dt) - fy(x, y - dt)) / (2 * dt)

  
  #let div(x, y) = (
    dfxx
  )

  #let N = 11
  #let lerp(t, lo, hi) = lo + t * (hi - lo)

  #cetz.canvas(length: 15pt, {
    import cetz.draw: *

    grid((-5, -5), (5, 5), stroke: gray)

    for n_y in range(N) {
      for n_x in range(N) {
        let x = lerp(n_x / (N - 1), -5, 5)
        let y = lerp(n_y / (N - 1), -5, 5)
        line((x, y), (rel: f(x, y)), mark: (end: ">"))
      }
    }
  })

  #cetz.canvas(length: 15pt, {
    import cetz.draw: *

    grid((-5, -5), (5, 5), stroke: gray)

    for n_y in range(N) {
      for n_x in range(N) {
        let x = lerp(n_x / (N - 1), -5, 5)
        let y = lerp(n_y / (N - 1), -5, 5)
        line((x, y), (rel: f(x, y)), mark: (end: ">"))
      }
    }
  })
]*/