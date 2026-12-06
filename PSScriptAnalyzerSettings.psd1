# Regeln fuer PSScriptAnalyzer, genutzt von der CI (Job scripts) und von Editoren, die die Datei im Wurzelordner finden.
# Geprueft werden Syntaxfehler (ParseError), Fehler und Warnungen. Ausgenommen sind Regeln, die fuer Konsolenwerkzeuge dieses Repos nicht passen.
@{
    Severity     = @('ParseError', 'Error', 'Warning')
    ExcludeRules = @(
        # Die Werkzeuge sind interaktive Konsolenskripte, farbige Statuszeilen ueber Write-Host sind gewollt.
        'PSAvoidUsingWriteHost',
        # Skriptlokale Hilfsfunktionen, keine exportierten Cmdlets: Namen wie Get-NewLogLines bleiben lesbar.
        'PSUseSingularNouns',
        'PSUseShouldProcessForStateChangingFunctions',
        # Erkennt die Nutzung von Skriptparametern in Funktionen und Skriptbloecken nicht und meldet sie falsch als unbenutzt.
        'PSReviewUnusedParameter'
    )
}
