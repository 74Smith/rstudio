import React from 'react';
import '@testing-library/jest-dom';
import { act, render } from '@testing-library/react';
import { AwsControl } from './AwsControl';
import { AWS } from './AWS';
import userEvent from '@testing-library/user-event';

test('AWS control smoke test', () => {
  render(<AwsControl/>);
});

test('AWS control renders roles, client contains roles', () => {
  const aws = new AWS();
  aws.credentials = [ 'role1', 'role2' ];
  const output = render(
    <AwsControl
      aws={ aws }
    />
  );

  const select = output.container.querySelector('#rstudio_label_aws_role');
  expect(select).not.toBeNull();

  const options = select?.children;
  expect(options).toHaveLength(2);
  expect(options?.item(0)).toHaveTextContent('role1');
  expect(options?.item(1)).toHaveTextContent('role2');
});

test('AWS control renders roles, no initial roles, client updates roles after mount', async () => {
  const aws = new AWS();
  const output = render(
    <AwsControl
      aws={ aws }
    />
  );

  const select = output.container.querySelector('#rstudio_label_aws_role');
  expect(select).not.toBeNull();

  const options = select?.children;
  expect(options).toHaveLength(0);

  aws.credentials = [ 'role1', 'role2' ];
  const credentials = aws.waitFor('credentials');

  await act(async () => {
    aws.fire('credentials', aws.credentials);
    await credentials;
  });

  expect(select).not.toBeNull();

  expect(options).toHaveLength(2);
  expect(options?.item(0)).toHaveTextContent('role1');
  expect(options?.item(1)).toHaveTextContent('role2');
});

test('AWS control responds to changing roles', async () => {
  const aws = new AWS();
  aws.credentials = [ 'role1', 'role2' ];
  const output = render(
    <AwsControl
      aws={ aws }
    />
  );

  const select = output.container.querySelector('#rstudio_label_aws_role');
  expect(select).not.toBeNull();

  const options = select?.children;
  expect(options).toHaveLength(2);
  expect(options?.item(0)).toHaveTextContent('role1');
  expect(options?.item(1)).toHaveTextContent('role2');

  aws.credentials = [ ...aws.credentials, 'role3' ];
  const credentials = aws.waitFor('credentials');

  await act(async () => {
    aws.fire('credentials', aws.credentials);
    await credentials;
  });

  expect(select).not.toBeNull();
  expect(options).toHaveLength(3);
  expect(options?.item(2)).toHaveTextContent('role3');
});

test('AWS control renders an error', async () => {
  const aws = new AWS();
  const output = render(
    <AwsControl
      aws={ aws }
    />
  );

  let errorEl = output.container.querySelector('.decoration.error');
  expect(errorEl).toBeNull();

  const error = aws.waitFor('error');

  await act(async () => {
    aws.fire('error', 'error');
    await error;
  });

  errorEl = output.container.querySelector('.decoration.error');
  expect(errorEl).not.toBeNull();
  expect(errorEl).toHaveTextContent('error');
});

test('AWS control clears error on select input', async () => {
  const aws = new AWS();
  aws.credentials = [ 'role1', 'role2' ];
  const output = render(
    <AwsControl
      aws={ aws }
    />
  );

  let errorEl = output.container.querySelector('.decoration.error');
  expect(errorEl).toBeNull();

  const error = aws.waitFor('error');

  await act(async () => {
    aws.fire('error', 'error');
    await error;
  });

  errorEl = output.container.querySelector('.decoration.error');
  expect(errorEl).not.toBeNull();
  expect(errorEl).toHaveTextContent('error');

  const select = output.container.querySelector<HTMLSelectElement>('#rstudio_label_aws_role');
  expect(select).not.toBeNull();
  userEvent.selectOptions(select!, 'role1');

  errorEl = output.container.querySelector('.decoration.error');
  expect(errorEl).toBeNull();
});

test('AWS control renders info about no roles', () => {
  const aws = new AWS();
  const output = render(
    <AwsControl
      aws={ aws }
    />
  );

  const decoEl = output.container.querySelector('.decoration:not(.error)');
  expect(decoEl).not.toBeNull();
  expect(decoEl).not.toBeEmptyDOMElement();
});

test('AWS control updates active role', async () => {
  const aws = new AWS();
  aws.credentials = [ 'role1', 'role2' ];
  const output = render(
    <AwsControl
      aws={ aws }
    />
  );

  expect(aws.activeCredential).not.toBeDefined();

  const setActive = aws.waitFor('set-active-credential');
  const select = output.container.querySelector<HTMLSelectElement>('#rstudio_label_aws_role');
  expect(select).not.toBeNull();
  userEvent.selectOptions(select!, 'role1');

  await setActive;
  expect(aws.activeCredential).toBe('role1');
});
