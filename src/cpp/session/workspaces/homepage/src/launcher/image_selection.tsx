import React, { useCallback, useContext, useEffect, useMemo, useState } from "react"
import { LauncherContext } from "./launcher_provider"
import type { Cluster, Image, LaunchSpec } from "@/lib/api/launcher_types"
import {
  Select,
  SelectTrigger,
  SelectValue,
  SelectContent,
  SelectGroup,
  SelectItem,
  SelectLabel
} from "@/components/ui/select"
import type { Workbench } from "@/lib/workbenches"
import { Button } from "@/components/ui/button"
import { Input } from "@/components/ui/input"
import { Label } from "@/components/ui/label"

export interface ImageSelectionProps {
  cluster: Cluster
  disabled?: boolean
}

export function ImageSelection({ cluster, disabled }: ImageSelectionProps) {
  const id = "rstudio_label_image"

  const launcherClient = useContext(LauncherContext)

  const [defaultImage, setDefaultImage] = useState(launcherClient.getDefaultImage())
  const [showCustom, setShowCustom] = useState(false)
  const [images, setImages] = useState<Image[]>([])
  const [image, setImage] = useState(launcherClient.spec.container_image || defaultImage)
  const [sessionImage, setSessionImage] = useState(launcherClient.session?.launch_parameters?.container_image)
  const [customImage, setCustomImage] = useState(image)

  const sessionImageOption = useMemo(() => {
    return !cluster.allowUnknownImages || !sessionImage ? null : sessionImage
  }, [cluster, sessionImage])

  const showImage = useMemo(() => {
    return cluster.supportsContainers && (!!images.length || !!cluster.allowUnknownImages || !!defaultImage)
  }, [defaultImage, images, cluster])

  const imageGroups = useMemo(() => {
    const groups = new Map<string, string[]>()

    const getPrefix = (str: string) => str.split("/").slice(0, -1).join("/") || "Other"

    // put the custom default in the list if it's not already there
    if (defaultImage && defaultImage !== sessionImage && !images.find((img) => img.image === defaultImage)) {
      groups.set(getPrefix(defaultImage), [defaultImage])
    }

    // put the custom image in the list if it's not already there
    if (customImage && customImage !== sessionImage && !images.find((img) => img.image === customImage)) {
      groups.set(getPrefix(customImage), [customImage])
    }

    for (const image of images) {
      // it just works - Todd Howard
      const prefix = getPrefix(image.image)
      let existingImages = groups.get(prefix)
      if (!existingImages) {
        existingImages = []
        groups.set(prefix, existingImages)
      }
      existingImages.push(image.image)
    }

    // take out the 'Other' group (if it's there) and append to last
    // position after sorting the array
    const other = groups.get("Other")
    groups.delete("Other")

    const result = Array.from(groups.entries()).sort((a, b) => {
      return a[0].localeCompare(b[0])
    })

    if (other) {
      result.push(["Other", other])
    }

    return result
  }, [defaultImage, customImage, images, sessionImage])

  useEffect(() => {
    const onSpecUpdated = (spec: Partial<LaunchSpec>) => {
      setSessionImage(launcherClient.session?.launch_parameters?.container_image)
      if (typeof spec.container_image === "string") {
        setImage(spec.container_image)
      }
    }

    launcherClient.on("spec-updated", onSpecUpdated)

    return () => {
      launcherClient.off("spec-updated", onSpecUpdated)
    }
  }, [launcherClient])

  useEffect(() => {
    const onWorkbenchUpdated = (workbench: Workbench) => {
      setImages(launcherClient.getAvailableImages(cluster, workbench))
      setDefaultImage(launcherClient.getDefaultImage())
    }

    launcherClient.on("set-workbench", onWorkbenchUpdated)
    const image = launcherClient.getDefaultImage()
    setDefaultImage(image)
    setCustomImage(image)
    setImages(launcherClient.getAvailableImages(cluster))

    return () => {
      launcherClient.off("set-workbench", onWorkbenchUpdated)
    }
  }, [cluster, launcherClient])

  const emptyGroupTitle = imageGroups.length === 1 ? "Available images" : "Other"

  const onInput = (value: string) => {
    launcherClient.setImage(value)
  }

  const onCustomInput = (evt: React.ChangeEvent<HTMLInputElement>) => {
    setCustomImage(evt.currentTarget.value)
    launcherClient.setImage(evt.currentTarget.value)
  }

  const onShowInput = useCallback(
    (ref: HTMLInputElement | null) => {
      if (!showCustom) {
        return
      }
      ref?.focus()
    },
    [showCustom]
  )

  return !showImage ? null : (
    <>
      <Label htmlFor={id}>Image</Label>
      {!(images.length && !disabled) ? (
        <Input disabled value={image ?? "Default"} />
      ) : (
        <div className="flex items-center justify-center">
          {showCustom ? (
            <>
              <Label htmlFor={id} className="edit-field center bi bi-pencil-fill flex" />
              <Input
                id={id}
                ref={onShowInput}
                className="custom-image"
                defaultValue={customImage}
                onBlur={onCustomInput}
              />
            </>
          ) : (
            <Select value={image} onValueChange={onInput}>
              <SelectTrigger id={id} className="flex-1">
                <SelectValue placeholder="Select image" />
              </SelectTrigger>
              <SelectContent>
                {!!sessionImageOption && (
                  <SelectGroup>
                    <SelectItem value={sessionImageOption}>{`${sessionImageOption} (session)`}</SelectItem>
                  </SelectGroup>
                )}
                {imageGroups.map(([group, images]) => (
                  <SelectGroup key={group || emptyGroupTitle}>
                    <SelectLabel>{group || emptyGroupTitle}</SelectLabel>
                    {images
                      .filter((img) => !!img)
                      .map((img) => (
                        <SelectItem key={img} value={img}>
                          {img.split("/").slice(-1)[0] + (img === defaultImage ? " (default)" : "")}
                        </SelectItem>
                      ))}
                  </SelectGroup>
                ))}
              </SelectContent>
            </Select>
          )}
          {cluster.allowUnknownImages && (
            <Button
              className="w-min-[8ch] ml-1"
              onClick={() => {
                if (!showCustom) {
                  setCustomImage(image)
                }
                setShowCustom(!showCustom)
              }}
            >
              {showCustom ? "Presets" : "Edit"}
            </Button>
          )}
        </div>
      )}
    </>
  )
}
