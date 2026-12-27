# The search model's fixtures

- `tiny.safetensors`, `tiny-tokenizer.json`: a net of chance numbers in the published files' forms (16 numbers a text,
  2 layers, 80 pieces), of our own making. `tiny.model` is what `tools/recall/make_model.py` makes of the two.
- `tiny.json`: what a reference in another language and another library (numpy, whole 32-bit floats, before the numbers
  were made one byte each) gives for some texts: the pieces, and the text's numbers.
- `bge-small-en-v1.5.json`: the same for the shipped model, the pieces by the published tokenizer, the numbers by the
  published weights, one byte each. The texts are our own.
- `tiny-modern.model`, `tiny-modern.json`: a net of the bigger model's kind, of chance numbers and words of our own, in
  the form in which that one is published (GGUF), and what a reference in another language gives for some texts, in
  doubles. `tools/recall/make_tiny_modern.py` makes both.
