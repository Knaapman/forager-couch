// The Android host fills in the last working address after validating it.
(() => {
  const field = document.getElementById('pc')
  const recent = document.getElementById('recent')
  field.addEventListener('input', () => {recent.hidden = true})
  field.addEventListener('focus', () => {
    if (!recent.hidden) field.select()
  })
})()
