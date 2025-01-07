import React, { useCallback, useContext, useEffect, useMemo, useState } from 'react';
import { LauncherContext } from './LauncherProvider';
import { Cluster, Image, LaunchSpec } from './LauncherModel';
import { Show } from '../comps/Show';
import { Select } from '../comps/Select';

export interface ImageSelectionProps {
  cluster: Cluster
  disabled?: boolean
}

export function ImageSelection({
  cluster,
  disabled
}: ImageSelectionProps) {

  const id = 'rstudio_label_image';

  const launcherClient = useContext(LauncherContext);

  const [ defaultImage, setDefaultImage ] = useState(launcherClient.getDefaultImage());
  const [ showCustom, setShowCustom ] = useState(false);
  const [ images, setImages ] = useState<Image[]>([]);
  const [ image, setImage ] = useState(launcherClient.spec.container_image || defaultImage);
  const [ sessionImage, setSessionImage ] = useState(launcherClient.session?.launch_parameters?.container_image);
  const [ customImage, setCustomImage ] = useState(image);

  const sessionImageOption = useMemo(() => {
    return (!cluster.allowUnknownImages || !sessionImage) ? null : sessionImage;
  }, [ cluster, sessionImage ]);
  
  const showImage = useMemo(() => {
    return (cluster.supportsContainers &&
        (images.length || cluster.allowUnknownImages || defaultImage));
  }, [ defaultImage, images, cluster ]);

  const imageGroups = useMemo(() => {
    const groups = new Map<string, string[]>();
    
    const getPrefix = (str: string) => str.split('/').slice(0, -1).join('/') || 'Other';

    // put the custom default in the list if it's not already there
    if (defaultImage && defaultImage !== sessionImage && !images.find(img => img.image === defaultImage)) {
      groups.set(getPrefix(defaultImage), [ defaultImage ]);
    }

    // put the custom image in the list if it's not already there
    if (customImage && customImage !== sessionImage && !images.find(img => img.image === customImage)) {
      groups.set(getPrefix(customImage), [ customImage ]);
    }

    for (const image of images) {
      // it just works - Todd Howard
      const prefix = getPrefix(image.image);
      let existingImages = groups.get(prefix);
      if (!existingImages) {
        existingImages = [];
        groups.set(prefix, existingImages);
      }
      existingImages.push(image.image);
    }

    // take out the 'Other' group (if it's there) and append to last
    // position after sorting the array
    const other = groups.get('Other');
    groups.delete('Other');

    const result = Array.from(groups.entries()).sort((a, b) => {
      return a[0].localeCompare(b[0]);
    });

    if (other) { result.push([ 'Other', other ]); }

    return result;
  }, [ defaultImage, customImage, images, sessionImage ]);

  useEffect(() => {
    const onSpecUpdated = (spec: Partial<LaunchSpec>) => {
      setSessionImage(launcherClient.session?.launch_parameters?.container_image);
      if (typeof spec.container_image === 'string') {
        setImage(spec.container_image);
      }
    };

    launcherClient.on('spec-updated', onSpecUpdated);

    return () => { 
      launcherClient.off('spec-updated', onSpecUpdated);
    };
  }, [ launcherClient ]);

  useEffect(() => {
    const onWorkbenchUpdated = (workbench: string) => {
      setImages(launcherClient.getAvailableImages(cluster, workbench));
      setDefaultImage(launcherClient.getDefaultImage());
    };

    launcherClient.on('set-workbench', onWorkbenchUpdated);
    const image = launcherClient.getDefaultImage();
    setDefaultImage(image);
    setCustomImage(image);
    setImages(launcherClient.getAvailableImages(cluster));

    return () => { 
      launcherClient.off('set-workbench', onWorkbenchUpdated);
    };
  }, [ cluster, launcherClient ]);

  const emptyGroupTitle = imageGroups.length === 1 ? 'Available images' : 'Other';

  const onInput = (evt: React.ChangeEvent<HTMLSelectElement>) => {
    launcherClient.setImage(evt.currentTarget.value);
  };

  const onCustomInput = (evt: React.ChangeEvent<HTMLInputElement>) => {
    setCustomImage(evt.currentTarget.value);
    launcherClient.setImage(evt.currentTarget.value);
  };

  const onShowInput = useCallback((ref: HTMLInputElement | null) => {
    if (!showCustom) { return; }
    ref?.focus();
  }, [ showCustom ]);

  return !showImage ? null : (
    <>
      <label htmlFor={ id }>Image</label> 
      <Show 
        when={ images.length && !disabled }
        fallback={ 
          <Select disabled id={ id } className="input disabled" defaultValue={ image }>
            <option value={ image }>{ image }</option>
          </Select>
        }
      >
        <div className="flex center">
          <Show 
            when={ !showCustom }
            fallback={
              <>
                <label htmlFor={ id } className="edit-field flex center bi bi-pencil-fill" />
                <input 
                  id={ id }
                  ref={ onShowInput }
                  className="custom-image" 
                  defaultValue={ customImage }
                  onBlur={ onCustomInput }
                />
              </>
            }
          >
            <Select
              id={ id }
              value={ image }
              onInput={ onInput }
              style={ { flex: 1 } }
            >
              { !!sessionImageOption && <option value={ sessionImageOption }>{ `${sessionImageOption} (session)` }</option> }
              { imageGroups.map(([ group, images ]) => 
                <optgroup key={ group || emptyGroupTitle } label={ group || emptyGroupTitle }>
                  {
                    images.map(img => 
                      <option key={ img } value={ img }>
                        { img.split('/').slice(-1)[0] + `${img === defaultImage ? ' (default)' : ''}` }
                      </option>
                    )
                  }
                </optgroup>
              ) }
            </Select>
          </Show>
          <Show when={ cluster.allowUnknownImages }>
            <button 
              type="button" 
              className="btn btn-default"
              style={ { minWidth: '8ch', marginLeft: '0.2em' } } 
              onClick={ () => { 
                if (!showCustom) { setCustomImage(image); }
                setShowCustom(!showCustom); 
              } }
            >
              { showCustom ? 'Presets' : 'Edit' }
            </button>
          </Show>
        </div>
      </Show>
    </>
  );

}
