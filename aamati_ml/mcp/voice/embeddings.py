"""Small local text embeddings (MiniLM or deterministic hash fallback)."""

from __future__ import annotations

import hashlib
import math
import os
import re
from typing import Iterable

_TOKEN = re.compile(r"[a-z0-9']+")

_DEFAULT_MINILM = os.environ.get(
    "AAMATI_EMBEDDING_MODEL",
    os.path.expanduser("~/.semantic_search/models/all-MiniLM-L6-v2"),
)
_FALLBACK_HUB = "sentence-transformers/all-MiniLM-L6-v2"


def cosine_similarity(a: list[float], b: list[float]) -> float:
    if len(a) != len(b) or not a:
        return 0.0
    dot = sum(x * y for x, y in zip(a, b))
    na = math.sqrt(sum(x * x for x in a))
    nb = math.sqrt(sum(y * y for y in b))
    if na <= 1e-12 or nb <= 1e-12:
        return 0.0
    return dot / (na * nb)


def _normalize(vec: list[float]) -> list[float]:
    norm = math.sqrt(sum(x * x for x in vec)) or 1.0
    return [x / norm for x in vec]


def _tokenize(text: str) -> list[str]:
    return _TOKEN.findall(text.lower())


def _hash_embed(text: str, dim: int) -> list[float]:
    tokens = _tokenize(text)
    if not tokens:
        return [0.0] * dim
    grams: list[str] = []
    for t in tokens:
        grams.append(t)
    for i in range(len(tokens) - 1):
        grams.append(f"{tokens[i]} {tokens[i + 1]}")
    for i in range(len(tokens) - 2):
        grams.append(f"{tokens[i]} {tokens[i + 1]} {tokens[i + 2]}")

    vec = [0.0] * dim
    for gram in grams:
        digest = hashlib.sha256(gram.encode("utf-8")).digest()
        for byte_i in range(0, min(16, len(digest)), 2):
            idx = int.from_bytes(digest[byte_i : byte_i + 2], "big") % dim
            sign = 1.0 if digest[byte_i] % 2 == 0 else -1.0
            weight = 1.0 + (len(gram) % 3) * 0.25
            vec[idx] += sign * weight
    return _normalize(vec)


class LocalTextEmbedder:
    """Embed text with MiniLM when available, else hashed n-grams."""

    def __init__(
        self,
        backend: str = "auto",
        dim: int = 384,
        model_path: str | None = None,
    ) -> None:
        self.backend = backend.lower().strip()
        self.dim = dim
        self.model_path = model_path or _DEFAULT_MINILM
        self._model = None
        self._resolved: str | None = None

    def _resolve_backend(self) -> str:
        if self._resolved:
            return self._resolved
        if self.backend == "hash":
            self._resolved = "hash"
            return self._resolved
        if self.backend == "minilm":
            self._resolved = "minilm"
            return self._resolved
        # auto
        if self._load_minilm(quiet=True):
            self._resolved = "minilm"
        else:
            self._resolved = "hash"
        return self._resolved

    def _load_minilm(self, quiet: bool = False) -> bool:
        if self._model is not None:
            return True
        try:
            from sentence_transformers import SentenceTransformer
        except ImportError:
            if not quiet:
                raise
            return False

        paths_to_try: Iterable[str] = []
        if os.path.isdir(self.model_path):
            paths_to_try = [self.model_path]
        else:
            paths_to_try = [self.model_path, _FALLBACK_HUB]

        for path in paths_to_try:
            try:
                self._model = SentenceTransformer(path)
                self.dim = int(self._model.get_sentence_embedding_dimension())
                return True
            except Exception:
                continue
        return False

    @property
    def resolved_backend(self) -> str:
        return self._resolve_backend()

    def embed(self, text: str) -> list[float]:
        resolved = self._resolve_backend()
        if resolved == "minilm":
            assert self._model is not None
            vector = self._model.encode(text, normalize_embeddings=True)
            return [float(x) for x in vector]
        return _hash_embed(text, self.dim)