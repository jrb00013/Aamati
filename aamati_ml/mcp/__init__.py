"""Local stdio MCP server and voice-outlier pipeline for Aamati."""


def create_mcp_app():
    from aamati_ml.mcp.server import create_mcp_app as _create

    return _create()


__all__ = ["create_mcp_app"]