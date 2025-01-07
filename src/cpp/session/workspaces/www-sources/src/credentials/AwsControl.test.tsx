import React from 'react';
import '@testing-library/jest-dom';
import { act, render } from '@testing-library/react';
import { AwsControl } from './AwsControl';
import { AWS } from './AWS';
import userEvent from '@testing-library/user-event';

test('AWS control smoke test', () => {
  render(<AwsControl/>);
});

test('AWS control renders nothing if not used as a selection', () => {
  const output = render(<AwsControl/>);
  expect(output.container).toBeEmptyDOMElement();
});

test('AWS control renders roles, client contains roles', () => {
  const aws = new AWS();
  aws.credentials = [ 'role1', 'role2' ];
  const output = render(
    <AwsControl
      select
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
      select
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
      select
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

test('AWS control updates active role', async () => {
  const aws = new AWS();
  aws.credentials = [ 'role1', 'role2' ];
  const output = render(
    <AwsControl
      select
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
