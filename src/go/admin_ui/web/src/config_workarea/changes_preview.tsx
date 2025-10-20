import { Card, CardContent, CardDescription, CardHeader, CardTitle } from "@/components/ui/card"
import { Errors } from "@/components/ui/errors"
import { Updating } from "@/icons/updating"
import { FieldSchemaType, FieldSchemaValue } from "@/lib/api"
import { useDataStore } from "@/lib/store"
import { fieldValueToString, findTitle, isDraftField, isDraftSection } from "@/lib/utils"
import { useId, useMemo, useState } from "react"
import { validateChanges } from "./config_client"
import { Button } from "@/components/ui/button"
import { EyeIcon, EyeOffIcon } from "lucide-react"
import { DiffAction } from "@/lib/diff"

/**
 * Hook to show the validation results.
 *
 * The validation results are updated after a save or validate API call.
 */
const useValidationResults = () => {
  const { config } = useDataStore()
  return useMemo(() => {
    return validateChanges(config)
  }, [config])
}

export function ChangesPreview() {
  const results = useValidationResults()

  const changes = [...results.diffs]
  const extraErrorNodes = [...results.errors.values()]
  const count = changes.reduce((acc, [, diffs]) => acc + diffs.filter((diff) => !diff.exclude).length, 0)

  return (
    <div>
      {extraErrorNodes.length > 0 && (
        <Card className="my-1">
          <CardHeader>
            <CardTitle>Alerts</CardTitle>
            <CardDescription>Additional errors, warnings, and information from validation</CardDescription>
          </CardHeader>
          <CardContent>
            {extraErrorNodes.map((node) => (
              <div key={node.cid}>
                <p className="font-bold"> {findTitle(node)}</p>
                <Errors errors={node.errors} />
              </div>
            ))}
          </CardContent>
        </Card>
      )}
      <h2 className="mt-6 px-4 text-2xl font-medium">Pending Changes ({count})</h2>
      <div className="ml-4 p-2">
        {changes.map(([key, diffs]) => (
          <div key={key} className="mb-2">
            <h2 className="font-bold">{key}</h2>
            <ul className="grid grid-cols-[repeat(4,max-content)]">
              {diffs.map((diff) => (
                <DiffEntryLine key={diff.target.cid} diff={diff} />
              ))}
            </ul>
          </div>
        ))}
      </div>
    </div>
  )
}

function format(type?: FieldSchemaType, value?: FieldSchemaValue) {
  return fieldValueToString(type ?? "string", value ?? null)
}

function useTextWidth(text: string, secure = false) {
  return useMemo(() => {
    if (!secure) {
      return ""
    }
    if (text.length === 0) {
      return ""
    }
    const el = document.createElement("span")
    el.style.position = "fixed"
    el.style.visibility = "hidden"
    el.style.whiteSpace = "nowrap"
    el.style.fontSize = "1rem"
    document.body.appendChild(el)
    el.innerText = text
    const width = Math.ceil(el.getBoundingClientRect().width)
    document.body.removeChild(el)
    return `${width.toString(10)}px`
  }, [text, secure])
}

function DiffEntryLine({ diff }: { diff: DiffAction }) {
  const showSecureToggle = isDraftField(diff.target) && diff.target.schema.secure === true
  const [plainText, setPlainText] = useState(!showSecureToggle)

  const sourceId = useId()
  const targetId = useId()

  const sourceWidth = useTextWidth(
    isDraftField(diff.target.source) ? format(diff.type, diff.target.source.value) : "",
    showSecureToggle
  )
  const targetWidth = useTextWidth(
    isDraftField(diff.target) ? format(diff.type, diff.target.value) : "",
    showSecureToggle
  )

  return isDraftField(diff.target) ? (
    <li
      className="group col-span-full ml-2 grid grid-cols-subgrid items-center gap-x-1"
      onMouseLeave={() => {
        setPlainText(!showSecureToggle)
      }}
      onBlur={(evt) => {
        if (!showSecureToggle) {
          return
        }
        if (evt.currentTarget.contains(evt.relatedTarget)) {
          return
        }
        setPlainText(false)
      }}
    >
      <div className="relative mr-6">
        <div className="absolute top-1/2 size-[.4rem] -translate-y-1/2 rounded rounded-full bg-current" />
        <div className="ml-4 flex items-center gap-1">
          {diff.target.key}
          {showSecureToggle && (
            <Button
              variant="ghost"
              size="icon"
              onClick={() => {
                setPlainText(!plainText)
              }}
              title={plainText ? "Hide plain text" : "Show plain text"}
              aria-label={plainText ? "Hide plain text" : "Show plain text"}
              aria-pressed={plainText}
              aria-controls={`${sourceId} ${targetId}`}
            >
              {plainText ? <EyeOffIcon className="size-4" /> : <EyeIcon className="size-4" />}
            </Button>
          )}
          :
        </div>
      </div>
      {isDraftField(diff.target.source) ? (
        showSecureToggle ? (
          <input
            id={sourceId}
            readOnly
            type={plainText ? "text" : "password"}
            style={{ width: `calc(${sourceWidth} + 1em)` }}
            className="justify-self-end px-1 text-right"
            value={format(diff.type, diff.target.source.value)}
          />
        ) : (
          <div className="justify-self-end px-1 text-right">{format(diff.type, diff.target.source.value)}</div>
        )
      ) : (
        <div />
      )}
      <Updating className="justify-self-center" />
      {showSecureToggle ? (
        <input
          id={targetId}
          readOnly
          type={plainText ? "text" : "password"}
          className="px-1"
          style={{ width: `calc(${targetWidth} + 1em)` }}
          value={format(diff.type, diff.target.value)}
        />
      ) : (
        <div className="px-1">{format(diff.type, diff.target.value)}</div>
      )}
      {!!diff.target.errors.length && <Errors className="col-span-full -my-1 pl-4" errors={diff.target.errors} />}
    </li>
  ) : isDraftSection(diff.target) ? (
    <li key={diff.target.cid} className="col-span-full">
      {diff.description}
      {!!diff.target.errors.length && <Errors className="col-span-full -my-1 pl-4" errors={diff.target.errors} />}
    </li>
  ) : null
}
